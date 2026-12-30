# Draws the wedding templates: seven sets, each of them with one idea that goes through all of its cards.
# Run it like make-templates.py, with MAKE_TEMPLATES set to the path of this file. ONLY=a,b draws only these.
#
# How the cards of real stationers are made was studied for this: one narrow column of small text with
# much air around it, names not much larger than needed, two to four inks on warm paper, and decorations
# that belong to the edge of the card. Nothing was copied from them.
"""exports: the files in card/ and sign/ that start with a name of the list at the end
used_by: nobody, the results are committed
related: studio-page.py, botanica.py, meson.build, ready_designs.py, app/widgets/gimpdesigns.c
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio templates | created
"""

import os

with open(os.path.join(os.path.dirname(os.path.abspath(os.environ['MAKE_TEMPLATES'])), 'studio-page.py')) as _f:
    exec(_f.read())


# ---- Meadow: cornflowers and grasses that grow up the sides ----

PAPER, GREEN, BLUE, INK = '#fbf7ec', '#7d8f68', '#4a68ad', '#3f4a3a'


def meadow(a, tall=.8, wide=.30, scale=1.0, dense=1.0):
    """Grows from the bottom edge, high at the sides and low in the middle."""
    w, h = a.w, a.h
    k = scale * min(w, h) / 1500

    def half():
        plants = []
        n = int(13 * dense)
        for i in range(n):
            t = i / (n - 1)
            foot = w * (.015 + .40 * t)
            top = h - h * tall * max(.12, (1 - t) ** 1.7) * a.r.uniform(.84, 1.06)
            lean = -w * .035 * (1 - t) + w * .02 * a.r.uniform(-1, 1) + w * wide * .28 * (1 - t) ** 2
            plants.append((foot, foot + lean, top, t))
        a.r.shuffle(plants)
        for i, (x0, x1, y1, t) in enumerate(plants):
            y0 = h + 30
            kind = ('corn', 'grass', 'sprig', 'daisy', 'corn', 'sprig', 'spike', 'bud', 'sprig', 'corn', 'grass',
                    'daisy', 'sprig')[i % 13]
            mid = ((x0 + x1) / 2 + w * .012 * a.r.uniform(-1, 1), (y0 + y1) / 2)
            points = [(x0, y0), mid, (x1, y1)]
            if kind == 'sprig':
                a.sprig(points, mix(GREEN, '#a9b58d', a.r.random()), 66 * k, max(7, int((y0 - y1) / 62 / k)), .24, 40,
                        thick=5 * k)
            elif kind == 'grass':
                a.grass(points, '#b9ac7d', 12, 27 * k, 3.4 * k)
            elif kind == 'spike':
                a.spike(points, '#8f9fd0', GREEN, 22, 25 * k, 4 * k)
            else:
                _, angle = a.stem(x0, y0, x1, y1, a.r.uniform(-.05, .05), GREEN, 6 * k, 3 * k)
                for j in range(3):
                    s = .25 + .2 * j
                    lx, ly = x0 + (x1 - x0) * s, y0 + (y1 - y0) * s
                    a.leaf(lx, ly, -90 + a.r.choice((-1, 1)) * 32, 92 * k, GREEN, .16, .1)
                if kind == 'corn':
                    a.cornflower(x1, y1, 78 * k * a.r.uniform(.85, 1.1), BLUE, angle, GREEN)
                elif kind == 'daisy':
                    a.daisy(x1, y1, 50 * k, '#ffffff', '#e2b04a', .7, a.r.uniform(-20, 20))
                else:
                    a.bud(x1, y1, 46 * k, BLUE, angle, GREEN)
    a.mirrored(half)


def meadow_top(a, scale=1.0):
    """The answer to it: a few stems hang in the upper corners."""
    k = scale * min(a.w, a.h) / 1500

    def half():
        a.sprig([(-20, 90 * k), (110 * k, 100 * k), (330 * k, 50 * k)], GREEN, 62 * k, 8, .24, 40, thick=5 * k)
        a.sprig([(60 * k, -20), (85 * k, 130 * k), (60 * k, 330 * k)], '#93a27a', 62 * k, 8, .24, 40, thick=5 * k)
        a.stem(-10, -10, 175 * k, 185 * k, .1, GREEN, 5 * k, 3 * k)
        a.cornflower(182 * k, 192 * k, 70 * k, BLUE, 48, GREEN)
    a.mirrored(half)


def meadow_invitation():
    d = Page(CARD, PAPER)
    d.art('Meadow', lambda a: meadow(a, .80, dense=1.4), seed=11)
    d.art('Corners', meadow_top, seed=5)
    d.stack(750, 410, (
        ('TOGETHER WITH THEIR FAMILIES', GARAMOND, 40, INK, .20, 62),
        ('CLARA', GARAMOND, 150, BLUE, .20, -38),
        ('and', GARAMOND_IT, 74, INK, 0, -26),
        ('TUDOR', GARAMOND, 150, BLUE, .20, 34),
        ('invite you to their wedding', GARAMOND_IT, 60, INK, .01, 34),
        ('SATURDAY, 5 JUNE 2027', GARAMOND, 42, INK, .18, 6),
        ("AT FOUR O'CLOCK", GARAMOND, 42, INK, .18, 38),
        ('The Old Orchard, Sibiu', GARAMOND_IT, 60, INK, .01, 0)), maxw=900, until=1480)
    d.save('card', 'meadow-invitation', 300)


def meadow_menu():
    d = Page(MENU, PAPER)
    d.art('Meadow', lambda a: meadow(a, .40, scale=1.05, dense=1.4), seed=21)
    y = d.stack(600, 210, (
        ('Clara & Tudor', GARAMOND_IT, 74, BLUE, .01, 18),
        ('MENU', GARAMOND, 120, INK, .34, 6)))
    d.rule(600, y + 6, 120, BLUE, 3)
    d.stack(600, y + 90, (
        ('TO START', GARAMOND, 38, BLUE, .24, 6),
        ('Spring peas, mint and fresh cheese', GARAMOND_IT, 62, INK, 0, 62),
        ('MAIN COURSE', GARAMOND, 38, BLUE, .24, 6),
        ('Lamb with rosemary and new potatoes', GARAMOND_IT, 62, INK, 0, -4),
        ('or', GARAMOND_IT, 44, BLUE, 0, -4),
        ('Mushroom pie with wild herbs', GARAMOND_IT, 62, INK, 0, 62),
        ('DESSERT', GARAMOND, 38, BLUE, .24, 6),
        ('Honey cake with blueberries', GARAMOND_IT, 62, INK, 0, 62),
        ('LATER TONIGHT', GARAMOND, 38, BLUE, .24, 6),
        ('Coffee, cheese and wedding cake', GARAMOND_IT, 62, INK, 0, 0)), maxw=940, until=1720)
    d.save('card', 'meadow-menu', 300)


def meadow_place():
    d = Page(PLACE, PAPER)
    d.art('Meadow', lambda a: meadow(a, .84, scale=.86, dense=.8), seed=33)
    d.words('Elena', GARAMOND_IT, 150, BLUE, 525, 150, maxw=560)
    d.words('TABLE 4', GARAMOND, 32, INK, 525, 345, letters=.28)
    d.save('card', 'meadow-place-card', 300)


def meadow_welcome():
    d = Page(SIGN, PAPER)
    d.art('Meadow', lambda a: meadow(a, .74, scale=1.05, dense=1.25), seed=43)
    d.art('Corners', lambda a: meadow_top(a, .95), seed=6)
    d.stack(900, 520, (
        ('Welcome', GARAMOND_IT, 300, BLUE, 0, 0),
        ('TO THE WEDDING OF', GARAMOND, 54, INK, .26, 70),
        ('CLARA & TUDOR', GARAMOND, 128, INK, .12, 40),
        ('5 June 2027', GARAMOND_IT, 84, BLUE, .02, 0)), maxw=1240)
    d.save('sign', 'meadow-welcome', 76)


# ---- Ribbon: a wavy edge, copperplate script and a bow ----

BLUSH, WINE, CREAM = '#f3cfd0', '#7c1f33', '#fdf6ee'


def ribbon_frame(d, edge=60, amplitude=17, length=74, back=BLUSH, front=CREAM, line=WINE, width=11):
    def draw(a):
        a.path(wavy(edge, edge, d.w - 2 * edge, d.h - 2 * edge, amplitude, length), front, line, width)
    return d.art('Wavy edge', draw, 0)


def ribbon_invitation():
    d = Page(CARD, BLUSH)
    ribbon_frame(d)
    d.art('Bow', lambda a: a.bow(750, 370, 200, WINE, 1.0), 1.5)
    d.stack(750, 790, (
        ('YOU ARE INVITED TO THE WEDDING OF', GARAMOND, 38, WINE, .20, 28),
        ('Isabela &', COPPER, 214, WINE, 0, -92),
        ('Matei', COPPER, 214, WINE, 0, 10),
        ('SATURDAY, THE TWELFTH OF SEPTEMBER', GARAMOND, 38, WINE, .16, 4),
        ("AT FIVE O'CLOCK IN THE AFTERNOON", GARAMOND, 38, WINE, .16, 50),
        ('VILLA ROSA', GARAMOND, 50, WINE, .22, 2),
        ('Bucharest', GARAMOND_IT, 54, WINE, 0, 58),
        ('DINNER · DANCING · CAKE', GARAMOND, 36, WINE, .24, 0)), maxw=1120, until=1850)
    d.save('card', 'ribbon-invitation', 300)


def ribbon_menu():
    d = Page(MENU, WINE)
    ribbon_frame(d, 56, 16, 72, WINE, BLUSH, WINE, 6)
    d.art('Bow', lambda a: a.bow(600, 300, 160, WINE, .9), 1.5)
    y = d.words('Menu', COPPER, 250, WINE, 600, 560).get_height() + 560
    d.stack(600, y + 20, (
        ('ANTIPASTI', GARAMOND, 38, WINE, .26, 4),
        ('Burrata, tomatoes and basil', GARAMOND_IT, 64, WINE, 0, 66),
        ('PRIMI', GARAMOND, 38, WINE, .26, 4),
        ('Pasta with lemon and butter', GARAMOND_IT, 64, WINE, 0, 66),
        ('SECONDI', GARAMOND, 38, WINE, .26, 4),
        ('Slow beef in red wine', GARAMOND_IT, 64, WINE, 0, -6),
        ('or sea bass with fennel', GARAMOND_IT, 64, WINE, 0, 66),
        ('DOLCI', GARAMOND, 38, WINE, .26, 4),
        ('Tiramisu and strawberries', GARAMOND_IT, 64, WINE, 0, 110),
        ('ISABELA & MATEI', GARAMOND, 36, WINE, .26, 0)), maxw=900, until=2480)
    d.save('card', 'ribbon-menu', 300)


def ribbon_save():
    d = Page(WIDE_CARD, WINE)
    ribbon_frame(d, 66, 18, 78, WINE, CREAM, BLUSH, 11)
    d.art('Bow', lambda a: a.bow(1050, 300, 170, WINE, .8), 1.5)
    d.stack(1050, 570, (
        ('Save the date', COPPER, 262, WINE, 0, -16),
        ('FOR THE WEDDING OF ISABELA & MATEI', GARAMOND, 44, WINE, .20, 54),
        ('12 . 09 . 2027', GARAMOND, 96, WINE, .14, 14),
        ('Bucharest · Invitation to follow', GARAMOND_IT, 60, WINE, 0, 0)), maxw=1640, until=1290)
    d.save('card', 'ribbon-save-the-date', 300)


def ribbon_reply():
    d = Page(SMALL, CREAM)
    ribbon_frame(d, 54, 15, 68, CREAM, CREAM, WINE, 9)
    d.words('Will you be there?', COPPER, 178, WINE, 825, 180, maxw=1300)
    d.words('PLEASE ANSWER BY THE FIRST OF AUGUST', GARAMOND, 36, WINE, 825, 420, letters=.18)
    d.words('Name', GARAMOND_IT, 52, WINE, 230, 560, 'left')
    d.rect(390, 622, 1030, 3, WINE, 'Line')
    for i, text in enumerate(('Yes, with joy', 'Sadly not')):
        x = 300 + i * 620
        d.frame('M%d 742h56v56h-56Z' % x, WINE, 4, 'Box')
        d.words(text, GARAMOND_IT, 60, WINE, x + 86, 730, 'left')
    d.words('Something you do not eat', GARAMOND_IT, 52, WINE, 230, 890, 'left')
    d.rect(770, 952, 650, 3, WINE, 'Line')
    d.words('The song that makes you dance', GARAMOND_IT, 52, WINE, 230, 1010, 'left')
    d.rect(860, 1072, 560, 3, WINE, 'Line')
    d.save('card', 'ribbon-reply', 300)


def ribbon_table():
    d = Page((1200, 1500), BLUSH)
    ribbon_frame(d, 60, 16, 72)
    d.art('Bow', lambda a: a.bow(600, 330, 170, WINE, .85), 1.5)
    d.words('TABLE', GARAMOND, 54, WINE, 600, 640, letters=.36)
    d.words('7', COPPER, 620, WINE, 585, 660)
    d.save('card', 'ribbon-table-number', 300)


# ---- Lemons: the south, blue tiles and a long table ----

SEA, SUN, LEAF, CHALK = '#2f5597', '#f0c541', '#6f8f57', '#fffaf0'


def tiles(a, x, y, w, h, size, color):
    """A border of painted tiles. size is changed a little so that they fit."""
    def tile(cx, cy, s):
        a.path('M%.1f %.1fh%.1fv%.1fh-%.1fZ' % (cx - s / 2 + 2, cy - s / 2 + 2, s - 4, s - 4, s - 4), '#ffffff', color, 2.5)
        for k in range(4):
            t = k * 90 + 45
            tip = polar(cx, cy, t, s * .56)
            a.path('M%.1f %.1fQ%.1f %.1f %.1f %.1fQ%.1f %.1f %.1f %.1fZ' % (
                cx, cy, *polar(*polar(cx, cy, t, s * .32), t - 90, s * .17), *tip,
                *polar(*polar(cx, cy, t, s * .32), t + 90, s * .17), cx, cy), color)
            a.path('M%.1f %.1fA%.1f %.1f 0 0 1 %.1f %.1f' % (
                *polar(cx, cy, k * 90 - 26, s * .43), s * .2, s * .2, *polar(cx, cy, k * 90 + 26, s * .43)),
                'none', color, 3.5)
        a.dot(cx, cy, s * .075, SUN)
    nx, ny = round(w / size), round(h / size)
    sx, sy = w / nx, h / ny
    s = min(sx, sy)
    for i in range(nx):
        for yy in (y + s / 2, y + h - s / 2):
            tile(x + sx * (i + .5), yy, s)
    for j in range(1, ny - 1):
        for xx in (x + s / 2, x + w - s / 2):
            tile(xx, y + sy * (j + .5), s)


def lemon_branch(a, x, y, k, flip=1):
    def at(u, v):
        return x + flip * u * k, y + v * k
    main = [at(-380, -60), at(-120, 10), at(140, -20), at(390, 60)]
    a.line(main, 12 * k, 5 * k, '#8a6f4d')
    for u, v, turn, size in ((-330, -70, -120, 150), (-300, -30, 110, 160), (-210, -10, -70, 170), (-150, 20, 80, 150),
                             (-40, 10, -110, 165), (30, 0, -60, 175), (130, -10, -100, 150), (170, 0, 60, 160),
                             (260, 20, -50, 160), (330, 50, 80, 140), (385, 60, 10, 170), (60, 10, 95, 150)):
        tone = mix(LEAF, '#4f7048', a.r.random())
        a.leaf(*at(u, v), turn if flip > 0 else 180 - turn, size * k, tone, .36, .1)
    for u, v, s, turn in ((-215, 145, 215, 72), (15, 175, 235, 98), (235, 165, 205, 64)):
        a.line([at(u, v - 150), at(u + 6, v - 90)], 6 * k, 5 * k, '#8a6f4d')
        a.lemon(*at(u, v), s * k, SUN, turn if flip > 0 else 180 - turn)
    for u, v in ((-90, 62), (128, 58), (-290, 30)):
        px, py = at(u, v)
        a.petals(px, py, 5, 4, 46 * k, .55, '#ffffff', a.r.uniform(0, 60), 0, .85, 0, '#d9d3c0')
        a.dot(px, py, 9 * k, '#e0a93a')


def lemon_invitation():
    d = Page(CARD, CHALK)
    d.art('Tiles', lambda a: tiles(a, 45, 45, 1410, 2010, 128, SEA), 1.0)
    d.art('Lemons', lambda a: lemon_branch(a, 750, 450, .98), seed=4)
    d.stack(750, 880, (
        ('COME AND EAT WITH US', SANS, 34, SEA, .30, 34),
        ('Sofia & Luca', EDIT_IT, 206, SEA, -.01, 6),
        ('are getting married', EDIT_IT, 74, SEA, 0, 56),
        ('FRIDAY, 18 JUNE 2027', SANS, 38, SEA, .22, 10),
        ('6 IN THE EVENING', SANS, 38, SEA, .22, 60),
        ('Under the lemon trees, Constanța', EDIT_IT, 70, SEA, 0, 0)), maxw=1080, until=1790)
    d.save('card', 'lemon-invitation', 300)


def lemon_menu():
    d = Page(MENU, CHALK)
    d.art('Tiles', lambda a: tiles(a, 40, 40, 1120, 2620, 112, SEA), 1.0)
    d.art('Lemons', lambda a: lemon_branch(a, 590, 380, .76), seed=9)
    d.stack(600, 700, (
        ('Buon appetito', EDIT_IT, 140, SEA, -.01, 54),
        ('FIRST', SANS, 32, SEA, .32, 8),
        ('Grilled bread, olives, anchovies', EDIT, 66, SEA, 0, 62),
        ('THEN', SANS, 32, SEA, .32, 8),
        ('Lemon ravioli with ricotta', EDIT, 66, SEA, 0, 62),
        ('AFTER THAT', SANS, 32, SEA, .32, 8),
        ('Whole fish from the fire', EDIT, 66, SEA, 0, -4),
        ('Potatoes, capers and green beans', EDIT, 66, SEA, 0, 62),
        ('AT LAST', SANS, 32, SEA, .32, 8),
        ('Lemon sorbet and almond cake', EDIT, 66, SEA, 0, 96)), maxw=880, until=2170)

    def slices(a):
        for i in range(3):
            a.lemon(430 + i * 170, 2370, 132, SUN, slice_=True)
    d.art('Slices', slices)
    d.save('card', 'lemon-menu', 300)


def lemon_table():
    d = Page((1200, 1500), CHALK)
    d.art('Tiles', lambda a: tiles(a, 40, 40, 1120, 1420, 112, SEA), 1.0)
    d.words('TABLE', SANS, 46, SEA, 600, 270, letters=.36)
    d.words('12', EDIT, 520, SEA, 600, 270, letters=-.02)
    d.art('Lemons', lambda a: lemon_branch(a, 600, 1010, .76), seed=14)
    d.save('card', 'lemon-table-number', 300)


def lemon_bar():
    d = Page(SIGN, CHALK)
    d.art('Tiles', lambda a: tiles(a, 50, 50, 1700, 2300, 154, SEA), 1.0)
    d.art('Lemons', lambda a: lemon_branch(a, 900, 470, 1.05), seed=17)
    d.stack(900, 800, (
        ('The bar', EDIT_IT, 250, SEA, -.02, 40),
        ('LIMONCELLO SPRITZ', SANS, 60, SEA, .22, 4),
        ('limoncello, prosecco, mint', EDIT_IT, 72, SEA, 0, 66),
        ('THE SOFIA', SANS, 60, SEA, .22, 4),
        ('gin, elderflower, cucumber', EDIT_IT, 72, SEA, 0, 66),
        ('THE LUCA', SANS, 60, SEA, .22, 4),
        ('red vermouth, orange, soda', EDIT_IT, 72, SEA, 0, 66),
        ('LEMONADE', SANS, 60, SEA, .22, 4),
        ('for the drivers and the small ones', EDIT_IT, 72, SEA, 0, 0)), maxw=1300, until=2130)
    d.save('sign', 'lemon-bar', 76)


# ---- Editorial: only type, like the cover of a magazine ----

STONE, COAL, MOSS = '#e9e6db', '#22241f', '#56604a'


def editorial_invitation():
    d = Page(CARD, STONE)
    d.words('SATURDAY', SANS, 32, COAL, 105, 110, 'left', letters=.26)
    d.words('THE THIRD OF JULY', SANS, 32, COAL, 1395, 110, 'right', letters=.26)
    first = d.fit('ANDREEA', BODONI, COAL, 90, 215, 1320, -.02)
    y = 215 + first.get_height() * .86
    d.fit('&VLAD', BODONI, COAL, 90, y, 1320, -.02)
    d.words('are getting married', EDIT_IT, 150, MOSS, 750, 1150)
    d.words('and would be sad to do it without you', EDIT_IT, 66, COAL, 750, 1330)
    d.rect(105, 1620, 1290, 3, COAL, 'Line')
    for x, align, title, text in ((105, 'left', 'WHEN', '3 July 2027\n16:30, until late'),
                                  (750, 'center', 'WHERE', 'Palatul Noblesse\nBucharest'),
                                  (1395, 'right', 'WEAR', 'What you like\nto dance in')):
        d.words(title, SANS, 28, MOSS, x, 1660, align, letters=.30)
        d.words(text, EDIT, 60, COAL, x, 1712, align)
    d.rect(105, 1890, 1290, 3, COAL, 'Line')
    d.words('ANDREEAANDVLAD.COM', SANS, 28, COAL, 750, 1935, letters=.30)
    d.save('card', 'editorial-invitation', 300)


def editorial_save():
    d = Page(CARD, COAL)
    d.photo(105, 105, 1290, 1130, '#4a4d44', '#8d9184')
    d.fit('SAVE', BODONI, STONE, 90, 1105, 1320, -.02)
    d.words('the date', EDIT_IT, 230, '#d9b46a', 750, 1640)
    d.words('03.07.27', SANS, 40, STONE, 105, 1940, 'left', letters=.2)
    d.words('ANDREEA & VLAD', SANS, 40, STONE, 1395, 1940, 'right', letters=.2)
    d.save('card', 'editorial-save-the-date', 300)


def editorial_day():
    d = Page(CARD, STONE)
    d.words('The order', BODONI, 230, COAL, 105, 60, 'left', letters=-.02)
    d.words('of the day', EDIT_IT, 220, MOSS, 1395, 300, 'right')
    y = 640
    for hour, what, where in (('16:30', 'Ceremony', 'in the garden, bring your sunglasses'),
                              ('17:15', 'Champagne', 'and small things to eat, on the terrace'),
                              ('19:00', 'Dinner', 'three courses and four short speeches'),
                              ('21:30', 'First dance', 'please join in after one minute'),
                              ('00:00', 'Cake', 'and hot soup for the brave'),
                              ('03:00', 'Last song', 'the taxis are at the gate')):
        d.rect(105, y, 1290, 3, COAL, 'Line')
        d.words(hour, SANS, 40, COAL, 105, y + 58, 'left', letters=.08)
        d.words(what, BODONI, 92, COAL, 400, y + 14, 'left')
        d.words(where, EDIT_IT, 50, MOSS, 404, y + 128, 'left')
        y += 222
    d.rect(105, y, 1290, 3, COAL, 'Line')
    d.save('card', 'editorial-order-of-the-day', 300)


# ---- Olive: a stone arch, a monogram and olive branches ----

LINEN, OLIVE, BARK, GOLD = '#f4efe3', '#76835a', '#48503a', '#a98645'


def olive_corners(a, k=1.0, both=True):
    def half():
        a.olive([(-30, a.h * .30), (100 * k, a.h * .30 - 220 * k), (330 * k, a.h * .30 - 480 * k)], OLIVE, '#4d5139', 104 * k, 12, 6 * k)
        a.olive([(-30, a.h * .19), (120 * k, a.h * .19 - 110 * k), (420 * k, a.h * .19 - 260 * k)], '#8c9a6c', '#6b6f45', 96 * k, 11, 6 * k)
    a.mirrored(half) if both else half()


def olive_invitation():
    d = Page(CARD, OLIVE)
    d.art('Arch', lambda a: a.path(arch(95, 95, 1310, 1910), LINEN), 0)
    d.frame(arch(128, 128, 1244, 1844), GOLD, 5, 'Fine line')

    def branches(a):
        def half():
            a.olive([(560, 610), (430, 560), (345, 430)], OLIVE, '#4d5139', 92, 10, 5)
        a.mirrored(half)
    d.art('Olive branches', branches, seed=8)
    d.words('A', GARAMOND, 190, BARK, 672, 345)
    d.words('R', GARAMOND, 190, BARK, 838, 395)
    d.rect(749, 372, 3, 215, GOLD, 'Line')
    d.stack(750, 760, (
        ('WITH THE BLESSING OF THEIR PARENTS', GARAMOND, 36, BARK, .18, 44),
        ('Ana Maria', GARAMOND_IT, 190, BARK, 0, -52),
        ('&', GARAMOND_IT, 92, GOLD, 0, -46),
        ('Radu Ștefan', GARAMOND_IT, 190, BARK, 0, 26),
        ('ASK YOU TO SHARE THEIR JOY', GARAMOND, 36, BARK, .18, 48),
        ('Sunday, 22 August 2027', GARAMOND_IT, 64, BARK, 0, 30),
        ("ST NICHOLAS CHURCH, 2 O'CLOCK", GARAMOND, 38, BARK, .16, 6),
        ("STONE BARN, 5 O'CLOCK", GARAMOND, 40, BARK, .16, 0)), maxw=1080, until=1800)
    d.save('card', 'olive-invitation', 300)


def olive_details():
    d = Page(CARD, LINEN)
    d.frame(notched(80, 80, 1340, 1940, 70), GOLD, 5, 'Frame')
    d.frame(notched(104, 104, 1292, 1892, 70), GOLD, 2.5, 'Fine line')
    d.words('Good to know', GARAMOND_IT, 170, BARK, 750, 190)
    y = 500
    for title, text in (('GETTING THERE', 'A bus leaves from the church at half past three\nand comes back at one and at three.'),
                        ('SLEEPING', 'We keep rooms at Casa Verde until the first of July.\nSay that you are with Ana and Radu.'),
                        ('WHAT TO WEAR', 'Linen, flowers and flat shoes:\nthere is grass everywhere.'),
                        ('GIFTS', 'You are the gift. If you insist,\nwe are saving for a very old house.')):
        y = d.stack(750, y, ((title, GARAMOND, 40, GOLD, .24, 6), (text, GARAMOND_IT, 54, BARK, 0, 96)), maxw=1120)

    def branch(a):
        a.olive([(470, 1905), (750, 1845), (1030, 1905)], OLIVE, '#4d5139', 80, 13, 5)
    d.art('Olive branch', branch, seed=3)
    d.save('card', 'olive-details', 300)


def olive_seats():
    d = Page(SIGN, LINEN)
    d.art('Olive branches', lambda a: olive_corners(a, .80), seed=12)
    d.stack(900, 390, (('Find your seat', GARAMOND_IT, 220, BARK, 0, 26), ('ANA MARIA & RADU', GARAMOND, 48, GOLD, .28, 0)))
    names = ('Elena\nMihai\nIoana\nPaul\nSara\nAlex', 'Dan\nMaria\nVictor\nCarmen\nLuca\nEva', 'Petru\nAlina\nTeo\nIrina\nGabi\nHoria')
    for i in range(6):
        x, y = 400 + (i % 3) * 500, 940 + (i // 3) * 700
        d.stack(x, y, (('TABLE %d' % (i + 1), GARAMOND, 50, GOLD, .24, 14), (names[i % 3], GARAMOND_IT, 66, BARK, 0, 0)))
    d.save('sign', 'olive-seating', 76)


def olive_table():
    d = Page((1200, 1500), OLIVE)
    d.art('Arch', lambda a: a.path(arch(80, 80, 1040, 1340), LINEN), 0)
    d.frame(arch(110, 110, 980, 1280), GOLD, 5, 'Fine line')

    def branches(a):
        def half():
            a.olive([(560, 1210), (420, 1160), (300, 1010)], OLIVE, '#4d5139', 88, 11, 5)
        a.mirrored(half)
    d.art('Olive branches', branches, seed=19)
    d.words('TABLE', GARAMOND, 54, GOLD, 600, 330, letters=.34)
    d.words('3', GARAMOND, 560, BARK, 600, 330)
    d.save('card', 'olive-table-number', 300)


# ---- Ink garden: a pen, a few spots of color and a hand-drawn frame ----

IVORY, PEN, CORAL, SKY, MINT = '#fdf7ef', '#2e3350', '#f0a892', '#a9c3e4', '#c3d6b4'


def ink_bunch(a, x, y, k):
    """A few stems, tied with a bow."""
    w = 6.5 * k
    knot = (x, y + 330 * k)
    heads = ((-215, -40, 'tulip', CORAL), (-90, -190, 'flower', SKY), (70, -80, 'flower', CORAL), (205, -210, 'tulip', '#f6d58c'),
             (255, 20, 'flower', '#f6d58c'), (-10, -330, 'tulip', SKY))
    for dx, dy, kind, fill in heads:
        a.line([(x + dx * k, y + dy * k + 40 * k), (x + dx * .45 * k, y + 140 * k), knot], w * .8, w * .8, PEN)
    for dx, dy, turn in ((-190, 90, -150), (-120, 160, 165), (150, 150, 10), (190, 90, -40), (20, 60, -100), (-60, 40, -70)):
        a.ink_leaf(x + dx * .5 * k, y + (dy + 60) * k, turn, 170 * k, PEN, w * .8, MINT, .34)
    for i in range(5):
        dx = (i - 2) * 38
        a.line([knot, (x + dx * .7 * k, y + 470 * k), (x + dx * 1.7 * k, y + 580 * k)], w * .8, w * .8, PEN)
    for dx, dy, kind, fill in heads:
        if kind == 'tulip':
            a.ink_tulip(x + dx * k, y + (dy + 60) * k, 170 * k, PEN, w, fill, -90 + dx * .10)
        else:
            a.ink_flower(x + dx * k, y + dy * k, 112 * k, PEN, w, fill, .84, dx * .1)
    a.bow(*knot, 150 * k, CORAL, .9, (PEN, w * .8, CORAL))


def ink_invitation():
    d = Page(CARD, IVORY)
    d.art('Frame', lambda a: rough_frame(a, 80, 80, 1340, 1940, PEN, 8), 1.5)
    d.art('Bouquet', lambda a: ink_bunch(a, 750, 600, 1.0), seed=7)
    d.stack(750, 1220, (
        ('Mara & Alex', BRUSH_SCRIPT, 250, PEN, 0, -28),
        ('finally said yes', EDIT_IT, 80, PEN, 0, 44),
        ('SATURDAY 8 MAY 2027 · 3 PM', SANS, 38, PEN, .20, 10),
        ('THE GLASSHOUSE, CLUJ', SANS, 38, PEN, .20, 54),
        ('Come for the vows, stay for the dancing', EDIT_IT, 62, PEN, 0, 0)), maxw=1140)
    d.save('card', 'ink-invitation', 300)


def ink_menu():
    d = Page(MENU, IVORY)
    d.art('Frame', lambda a: rough_frame(a, 66, 66, 1068, 2568, PEN, 8), 1.5)

    def flowers(a):
        a.line([(600, 2560), (585, 2380), (600, 2270)], 6, 6, PEN)
        for x, y, s, f in ((600, 2215, 120, CORAL), (330, 2350, 96, SKY), (870, 2350, 96, '#f6d58c')):
            a.line([(x, y + 60), (600 + (x - 600) * .5, 2500), (600 + (x - 600) * .35, 2620)], 6, 6, PEN)
            a.ink_flower(x, y, s, PEN, 6.5, f, .84)
        for x, y, turn in ((470, 2480, -140), (730, 2480, -40), (250, 2520, -110), (950, 2520, -70), (560, 2420, -120), (640, 2420, -60)):
            a.ink_leaf(x, y, turn, 140, PEN, 5.5, MINT)
    d.art('Flowers', flowers, seed=6)
    d.words('Dinner', BRUSH_SCRIPT, 330, PEN, 600, 130)
    d.stack(600, 560, (
        ('BREAD', SANS, 34, '#d9785c', .30, 6), ('Warm, with salted butter', EDIT, 68, PEN, 0, 66),
        ('GARDEN', SANS, 34, '#d9785c', .30, 6), ('Asparagus, egg and lemon', EDIT, 68, PEN, 0, 66),
        ('FIRE', SANS, 34, '#d9785c', .30, 6), ('Roast chicken with tarragon', EDIT, 68, PEN, 0, -6),
        ('or a very good cauliflower', EDIT_IT, 68, PEN, 0, 66),
        ('SUGAR', SANS, 34, '#d9785c', .30, 6), ('Meringue, cream, strawberries', EDIT, 68, PEN, 0, 66),
        ('MIDNIGHT', SANS, 34, '#d9785c', .30, 6), ('Toasted cheese sandwiches', EDIT, 68, PEN, 0, 0)), maxw=900, until=1960)
    d.save('card', 'ink-menu', 300)


def ink_place():
    d = Page(PLACE, IVORY)
    d.art('Frame', lambda a: rough_frame(a, 34, 34, 982, 532, PEN, 6), 1.2)

    def flower(a):
        a.line([(185, 260), (200, 400), (180, 540)], 5.5, 5.5, PEN)
        a.ink_leaf(196, 420, -40, 110, PEN, 5, MINT)
        a.ink_leaf(192, 460, -150, 100, PEN, 5, MINT)
        a.ink_flower(185, 215, 100, PEN, 6, CORAL, .84)
    d.art('Flower', flower, seed=2)
    d.words('Victor', BRUSH_SCRIPT, 230, PEN, 640, 120, maxw=640)
    d.words('CHICKEN · TABLE 2', SANS, 28, PEN, 640, 405, letters=.24)
    d.save('card', 'ink-place-card', 300)


def ink_thanks():
    d = Page(WIDE_CARD, IVORY)
    d.art('Frame', lambda a: rough_frame(a, 80, 80, 1940, 1340, PEN, 8), 1.5)
    d.art('Bouquet', lambda a: ink_bunch(a, 540, 640, 1.06), seed=15)
    d.words('Thank you', BRUSH_SCRIPT, 300, PEN, 1455, 370, maxw=900)
    d.words('for the hugs, the dancing\nand for coming all that way.\nWe will never forget it.', EDIT_IT, 74, PEN, 1455, 730)
    d.words('MARA & ALEX', SANS, 40, PEN, 1455, 1100, letters=.24)
    d.save('card', 'ink-thank-you', 300)


# ---- Candlelight: winter, dark green, gold and berries ----

PINE, CANDLE, ROSEHIP, FROST = '#1f3a33', '#e3c27c', '#b5423c', '#f6eedd'


def winter_garland(a, y, k=1.0, up=False):
    def half():
        s = -1 if up else 1
        for i in range(7):
            x = a.w * (.02 + .075 * i)
            drop = (260 - i * 27) * k * a.r.uniform(.85, 1.1)
            points = [(x - 40 * k, y - s * 40 * k), (x + 6 * k, y + s * drop * .5), (x + 40 * k, y + s * drop)]
            if i % 3 == 0:
                a.fern(points, '#6f8f78', 74 * k, 15, 5 * k)
            elif i % 3 == 1:
                a.sprig(points, '#8aa48c', 78 * k, 9, .30, 44, thick=5 * k)
            else:
                a.berries(points, ROSEHIP, '#7f9a80', 9, 13 * k, 4 * k)
        for x, dy, size, tone in ((.05, 60, 118, FROST), (.19, 30, 96, '#d9b0a0'), (.32, 14, 84, FROST)):
            a.anemone(a.w * x, y + s * dy * k, size * k, tone, '#2b2f3a', CANDLE, .92)
    a.mirrored(half)
    for x, dy, tone in ((.5, 20, '#d9b0a0'), (.42, 0, FROST), (.58, 2, FROST)):
        a.rose(a.w * x, y + (-1 if up else 1) * dy * k, 88 * k, tone) if x == .5 else \
            a.anemone(a.w * x, y + (-1 if up else 1) * dy * k, 72 * k, tone, '#2b2f3a', CANDLE)


def winter_invitation():
    d = Page(CARD, PINE)
    d.frame('M70 70H1430V2030H70Z', CANDLE, 5, 'Frame')
    d.art('Garland', lambda a: winter_garland(a, 60), seed=23)
    d.stack(750, 500, (
        ('BY CANDLELIGHT', GARAMOND, 42, CANDLE, .32, 34),
        ('Irina', COPPER, 260, FROST, 0, -66),
        ('and', GARAMOND_IT, 76, CANDLE, 0, -12),
        ('Sebastian', COPPER, 250, FROST, 0, 10),
        ('WILL BE MARRIED', GARAMOND, 42, FROST, .24, 52),
        ('Saturday, 11 December 2027', GARAMOND_IT, 66, FROST, 0, 8),
        ('FIVE IN THE EVENING', GARAMOND, 42, CANDLE, .24, 46),
        ('Castelul Cantacuzino, Bușteni', GARAMOND_IT, 62, FROST, 0, 0)), maxw=1160)

    def candles(a):
        for x, h in ((650, 130), (750, 190), (850, 110)):
            a.candle(x, 2028, 52, h, FROST)
    d.art('Candles', candles, 1.5)
    d.save('card', 'candlelight-invitation', 300)


def winter_menu():
    d = Page(MENU, PINE)
    d.frame('M56 56H1144V2644H56Z', CANDLE, 5, 'Frame')
    d.art('Garland', lambda a: winter_garland(a, 46, .92), seed=27)
    d.stack(600, 520, (
        ('Winter dinner', COPPER, 200, FROST, 0, 40),
        ('WARM', GARAMOND, 40, CANDLE, .30, 4), ('Pumpkin soup with chestnuts', GARAMOND_IT, 68, FROST, 0, 74),
        ('SLOW', GARAMOND, 40, CANDLE, .30, 4), ('Duck with red cabbage and plums', GARAMOND_IT, 68, FROST, 0, -4),
        ('or potato and leek pie', GARAMOND_IT, 68, FROST, 0, 74),
        ('SWEET', GARAMOND, 40, CANDLE, .30, 4), ('Walnut cake, burnt sugar, cream', GARAMOND_IT, 68, FROST, 0, 74),
        ('LATE', GARAMOND, 40, CANDLE, .30, 4), ('Mulled wine by the fire', GARAMOND_IT, 68, FROST, 0, 0)), maxw=960, until=2130)

    def candles(a):
        for x, h in ((490, 170), (600, 250), (710, 140)):
            a.candle(x, 2642, 60, h, FROST)
    d.art('Candles', candles, 1.5)
    d.save('card', 'candlelight-menu', 300)


for _name, _make in (
        ('meadow-invitation', meadow_invitation), ('meadow-menu', meadow_menu), ('meadow-place-card', meadow_place),
        ('meadow-welcome', meadow_welcome),
        ('ribbon-invitation', ribbon_invitation), ('ribbon-menu', ribbon_menu), ('ribbon-save-the-date', ribbon_save),
        ('ribbon-reply', ribbon_reply), ('ribbon-table-number', ribbon_table),
        ('lemon-invitation', lemon_invitation), ('lemon-menu', lemon_menu), ('lemon-table-number', lemon_table),
        ('lemon-bar', lemon_bar),
        ('editorial-invitation', editorial_invitation), ('editorial-save-the-date', editorial_save),
        ('editorial-order-of-the-day', editorial_day),
        ('olive-invitation', olive_invitation), ('olive-details', olive_details), ('olive-seating', olive_seats),
        ('olive-table-number', olive_table),
        ('ink-invitation', ink_invitation), ('ink-menu', ink_menu), ('ink-place-card', ink_place),
        ('ink-thank-you', ink_thanks),
        ('candlelight-invitation', winter_invitation), ('candlelight-menu', winter_menu)):
    if only(_name):
        _make()
        print('drawn', _name)
