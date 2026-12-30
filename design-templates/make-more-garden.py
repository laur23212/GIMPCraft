# Flowers, fruit and things from a walk, for people who want more like the lemons and the meadow.
# make-more-templates.py reads this file, it does not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: botanica.py
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | more templates | created
"""


# ---- what grows here ----

def orange_(a, x, y, s, turn=0, cut=False, color='#f08a24'):
    if cut:
        a.shape([polar(x, y, k * 40, s * a.r.uniform(.98, 1.02)) for k in range(9)], color)
        a.shape([polar(x, y, k * 40, s * .9) for k in range(9)], '#fff1d6')
        for k in range(9):
            t = turn + k * 40
            a.shape([polar(x, y, t, s * .12), polar(x, y, t - 15, s * .72), polar(x, y, t, s * .82), polar(x, y, t + 15, s * .72)], mix(color, '#ffc25a', a.r.uniform(.2, .55)))
            a.line([polar(x, y, t - 4, s * .3), polar(x, y, t - 6, s * .62)], s * .03, s * .015, '#ffdf9a', opacity=.8)
        return
    a.shape([polar(x, y, k * 40 + turn, s * a.r.uniform(.97, 1.03)) for k in range(9)], color)
    a.shape([polar(x + s * .13, y + s * .17, k * 40, s * .8) for k in range(9)], dark(color, .14), opacity=.55)
    a.shape([polar(x - s * .1, y - s * .12, k * 40, s * .66) for k in range(9)], light(color, .12), opacity=.7)
    for _ in range(18):
        q = polar(x, y, a.r.uniform(0, 360), s * a.r.uniform(.1, .84))
        a.dot(*q, s * .018, dark(color, .24), .55)
    p = polar(x, y, turn - 90, s * .8)
    for k in range(5):
        a.leaf(*p, k * 72, s * .15, '#6f8a45', .5, .02, half=False)
    a.line([polar(x, y, 205, s * .62), polar(x, y, 235, s * .7), polar(x, y, 262, s * .64)], s * .07, s * .04, light(color, .6), opacity=.85)


def blossom(a, x, y, s, color='#fffaf0', heart='#f0b53a'):
    a.petals(x, y, 5, s * .06, s, .52, color, a.r.uniform(0, 70), 0, .92, a.r.uniform(-20, 20), dark(color, .16))
    for i in range(11):
        q = polar(x, y, i * 33, s * a.r.uniform(.2, .34))
        a.line([(x, y), q], 2.4, 1.6, dark(heart, .1))
        a.dot(*q, s * .055, heart)


def citrus_branch(a, points, fruits, leaf=120, green='#5d7a45', color='#f08a24', flowers=True):
    a.sprig(points, green, leaf, 13, .38, 52, thick=9, bend=.1)
    spots = along_(points, 100)
    for t, s, side in fruits:
        x, y, d = spots[int(t * 100)]
        orange_(a, *polar(x, y, d + side * 80, s * .85), s, a.r.uniform(-30, 30), color=color)
    if flowers:
        for t in (.3, .52, .78, .95):
            x, y, d = spots[int(t * 100)]
            blossom(a, *polar(x, y, d + a.r.choice((-70, 70)), leaf * .36), leaf * .3)


def cherries(a, x, y, s, color='#b5182c', green='#5d7a45', turn=0):
    top = polar(x, y, -90 + turn, s * 3.4)
    for dx in (-1, 1):
        px, py = x + dx * s * .95, y + (0 if dx < 0 else s * .4)
        a.line([top, ((top[0] + px) / 2 + dx * s * .5, (top[1] + py) / 2 - s * .3), (px, py - s * .8)], s * .1, s * .09, dark(green, .1))
        a.shape([(px, py - s * .82), (px + s * .6, py - s * .9), (px + s, py - s * .1), (px + s * .62, py + s * .82), (px, py + s * .96), (px - s * .62, py + s * .82), (px - s, py - s * .1), (px - s * .6, py - s * .9)], color)
        a.shape([(px + s * .3, py - s * .5), (px + s * .84, py - s * .1), (px + s * .56, py + s * .68), (px, py + s * .84), (px + s * .2, py + s * .3)], dark(color, .3), opacity=.5)
        a.line([(px - s * .58, py + s * .1), (px - s * .6, py - s * .32), (px - s * .3, py - s * .6)], s * .17, s * .1, light(color, .62), opacity=.85)
    a.leaf(*top, 25 + turn, s * 2.2, green, .44)
    a.leaf(*top, 150 + turn, s * 1.8, light(green, .12), .44)


def fig(a, x, y, s, cut=False, turn=0):
    def draw():
        body = [(0, -1.15), (.2, -.8), (.62, -.3), (.86, .25), (.62, .8), (0, 1.0), (-.62, .8), (-.86, .25), (-.62, -.3), (-.2, -.8)]
        p = [(u * 100, v * 100) for u, v in body]
        if cut:
            a.shape(p, '#5a3350')
            a.shape([(u * 90, v * 92 + 1) for u, v in body], '#f3e2c0')
            a.shape([(u * 70, v * 66 + 14) for u, v in body], '#c8455a')
            a.shape([(u * 38, v * 36 + 22) for u, v in body], '#e88a84')
            for _ in range(70):
                t, k = a.r.uniform(0, 360), a.r.uniform(.42, .98)
                q = polar(0, 20, t, 56 * k)
                a.dot(q[0], q[1] * .98, 2.5, '#ffe3b0', .95)
        else:
            a.shape(p, '#54304f')
            a.shape([(10, -70), (52, -24), (78, 28), (54, 74), (6, 92), (34, 30)], '#3a1f3a', opacity=.6)
            for u in (-46, -22, 4, 28):
                a.line([(u * .25, -84), (u, -10), (u * 1.05, 66)], 3.4, 1.6, '#9a6a8c', opacity=.7)
            a.line([(-52, 10), (-48, -22), (-28, -52)], 11, 6, '#b98cae', opacity=.7)
        a.line([(0, -104), (6, -136)], 17, 12, '#6f7f45')
    at(a, x, y, draw, s / 100, turn)


def fig_leaf(a, x, y, angle, s, color='#5f7a4c'):
    p = []
    for t, r in ((180, .12), (128, .5), (112, .34), (76, .86), (58, .5), (38, .86), (20, .58), (0, 1.08), (-20, .58), (-38, .86), (-58, .5), (-76, .86), (-112, .34), (-128, .5)):
        p.append(polar(x, y, angle + t, s * r * a.r.uniform(.95, 1.05)))
    a.shape(p, color)
    for t in (0, 40, -40, 78, -78):
        a.line([(x, y), polar(x, y, angle + t, s * .4), polar(x, y, angle + t * .98, s * .74)], s * .035, s * .01, light(color, .42), opacity=.85)


def mushroom(a, x, y, s, cap='#b5532f', dots_='#fff3df'):
    a.shape([(x - s * .2, y - s * .8), (x + s * .2, y - s * .8), (x + s * .17, y - s * .3), (x + s * .3, y), (x, y + s * .06), (x - s * .3, y), (x - s * .17, y - s * .3)], '#f3e6d0')
    a.shape([(x + s * .04, y - s * .74), (x + s * .19, y - s * .74), (x + s * .15, y - s * .3), (x + s * .27, y), (x + s * .06, y + s * .02)], '#dcc7a8', opacity=.8)
    a.shape([(x - s * .76, y - s * .78), (x - s * .3, y - s * .68), (x + s * .3, y - s * .68), (x + s * .76, y - s * .78), (x + s * .3, y - s * .84), (x - s * .3, y - s * .84)], '#ead3b2')
    a.shape([(x - s * .8, y - s * .78), (x - s * .66, y - s * 1.2), (x - s * .24, y - s * 1.5), (x + s * .24, y - s * 1.5), (x + s * .66, y - s * 1.2), (x + s * .8, y - s * .78), (x + s * .3, y - s * .74), (x - s * .3, y - s * .74)], cap)
    a.shape([(x + s * .1, y - s * 1.46), (x + s * .6, y - s * 1.18), (x + s * .76, y - s * .8), (x + s * .3, y - s * .78), (x + s * .44, y - s * 1.1)], dark(cap, .26), opacity=.5)
    if dots_:
        for u, v, r in ((-.42, -1.08, .1), (-.06, -1.3, .11), (.3, -1.12, .085), (-.12, -.96, .07), (.54, -.92, .06), (-.62, -.88, .05)):
            a.shape([polar(x + u * s, y + v * s, k * 60, s * r * a.r.uniform(.85, 1.1)) for k in range(6)], dots_)


def shell(a, x, y, s, color='#f0b9a0', turn=0):
    def draw():
        n = 9
        rim = []
        for i in range(n * 2 + 1):
            t = -160 + i * 140 / (n * 2)
            rim.append(polar(0, 60, t, 122 if i % 2 else 112))
        a.path(smooth([(-16, 70)] + rim + [(16, 70)]) + 'Z', color)
        for i in range(n):
            t = -160 + (i + .5) * 140 / n
            a.line([polar(0, 60, t, 12), polar(0, 60, t, 108)], 3, 9, light(color, .45), opacity=.8)
            if i:
                a.line([polar(0, 60, t - 140 / n / 2, 12), polar(0, 60, t - 140 / n / 2, 110)], 2, 4, dark(color, .22), opacity=.6)
        for r in (52, 82, 102):
            a.path('M%.1f %.1fA%d %d 0 0 1 %.1f %.1f' % (*polar(0, 60, -158, r), r, r, *polar(0, 60, -22, r)), 'none', dark(color, .2), 2.4, .45)
        a.shape([(-34, 58), (34, 58), (28, 78), (0, 84), (-28, 78)], dark(color, .1))
    at(a, x, y, draw, s / 100, turn)


def spiral_shell(a, x, y, s, color='#e8d2b4', turn=0):
    def draw():
        a.shape([(-30, 62), (-52, 20), (-40, -20), (-26, -60), (0, -118), (26, -60), (42, -16), (54, 26), (26, 66)], color)
        for i, (y0, half) in enumerate(((-84, 17), (-56, 27), (-24, 38), (12, 49))):
            a.line([(-half, y0 + 6), (0, y0 + 15), (half, y0 - 4)], 5, 4, dark(color, .24))
            a.line([(-half * .7, y0 - 6), (0, y0 + 2), (half * .6, y0 - 10)], 7, 3, light(color, .5), opacity=.8)
        a.shape([(2, 28), (40, 14), (50, 40), (24, 66), (0, 58)], '#c98f78')
    at(a, x, y, draw, s / 100, turn)


def starfish(a, x, y, s, color='#e98a5a', turn=0):
    p = []
    for i in range(5):
        for dt, r in ((-14, .52), (0, 1.0), (14, .52), (36, .34)):
            p.append(polar(x, y, turn + i * 72 - 90 + dt, s * r))
    a.shape(p, color)
    for i in range(5):
        for k in range(1, 7):
            a.dot(*polar(x, y, turn + i * 72 - 90, s * k * .135), s * .03 * (1.2 - k * .1), light(color, .5))


def coral(a, x, y, s, color, turn=-90, deep=0):
    if deep > 4 or s < 14:
        return
    q = polar(x, y, turn, s)
    a.line([(x, y), polar((x + q[0]) / 2, (y + q[1]) / 2, turn + 90, s * a.r.uniform(-.1, .1)), q], 13 - deep * 2.2, 10.5 - deep * 2, color)
    a.dot(*q, 6 - deep, color)
    for t in ((-34, 30) if deep % 2 else (-26, 8, 38)):
        coral(a, *q, s * a.r.uniform(.6, .8), color, turn + t + a.r.uniform(-8, 8), deep + 1)


def bee(a, x, y, s, turn=0):
    def draw():
        for side, t in ((-1, -120), (1, -70)):
            a.group(lambda t=t: a.path(ring_path(0, -58, 30, 54), '#dcebf2', '#9fb7c4', 3, .9), 'rotate(%d)' % (t + 90))
        a.shape([(-60, 0), (-40, -34), (10, -40), (52, -20), (66, 6), (48, 30), (6, 40), (-42, 32)], '#f2b632')
        for u in (-22, 8, 36):
            a.line([(u, -36), (u + 7, 0), (u, 35)], 15, 13, '#33241a')
        disc(a, -58, -2, 26, '#33241a')
        disc(a, -66, -8, 6, '#ffffff')
        a.line([(-70, -24), (-88, -46)], 4, 3, '#33241a')
        a.line([(-58, -28), (-66, -54)], 4, 3, '#33241a')
    at(a, x, y, draw, s / 100, turn)


def teacup(a, x, y, s, china='#fdfbf6', rose='#e58a96', rim='#c99a4a'):
    disc(a, x, y + s * .62, s * 1.25, dark(china, .1), ry=s * .2)
    disc(a, x, y + s * .57, s * 1.22, china, ry=s * .185)
    disc(a, x, y + s * .57, s * 1.22, 'none', rim, s * .022, ry=s * .185)
    a.path('M%.1f %.1fc%.1f -%.1f %.1f %.1f -%.1f %.1f' % (x + s * .8, y - s * .3, s * .7, s * .3, s * .5, s * .62, s * .16, s * .56), 'none', china, s * .11)
    a.path('M%.1f %.1fc%.1f -%.1f %.1f %.1f -%.1f %.1f' % (x + s * .8, y - s * .3, s * .7, s * .3, s * .5, s * .62, s * .16, s * .56), 'none', rim, s * .02)
    a.path(smooth([(x - s * .92, y - s * .5), (x - s * .84, y - s * .1), (x - s * .6, y + s * .3), (x - s * .3, y + s * .52), (x + s * .3, y + s * .52), (x + s * .6, y + s * .3), (x + s * .84, y - s * .1), (x + s * .92, y - s * .5)]) + 'Z', china)
    a.shape([(x + s * .3, y - s * .4), (x + s * .84, y - s * .4), (x + s * .7, y + s * .1), (x + s * .3, y + s * .46), (x + s * .5, y)], dark(china, .1), opacity=.6)
    disc(a, x, y - s * .5, s * .92, china, ry=s * .17)
    disc(a, x, y - s * .48, s * .82, '#c4702c', ry=s * .13)
    disc(a, x, y - s * .5, s * .92, 'none', rim, s * .028, ry=s * .17)
    a.rose(x - s * .16, y + s * .06, s * .2, rose)
    for t in (170, 20, 60):
        a.leaf(x - s * .16 + math.cos(math.radians(t)) * s * .17, y + s * .06 + math.sin(math.radians(t)) * s * .17, t, s * .24, '#7f9a6a', .42)
    a.dot(x + s * .3, y - s * .06, s * .05, light(rose, .2))


from botanica import along as along_


# ---- oranges ----

@design
def orange_invitation():
    d = Board(CARD, '#fff8e8')
    green, rust = '#3f5a38', '#d2601a'

    def grove(a):
        citrus_branch(a, [(-60, 420), (300, 250), (640, 300)], ((.42, 150, 1), (.72, 118, 1)), 150)
        citrus_branch(a, [(CW + 60, 360), (1180, 230), (860, 210)], ((.4, 140, -1), (.76, 110, -1)), 150)
        citrus_branch(a, [(150, -60), (420, 90), (760, 60)], ((.55, 100, 1),), 130)
        citrus_branch(a, [(-60, 1640), (260, 1860), (640, 1900)], ((.3, 150, -1), (.62, 128, -1)), 150)
        citrus_branch(a, [(CW + 60, 1600), (1250, 1850), (900, 1930)], ((.32, 160, 1), (.66, 120, 1)), 150)
        orange_(a, 820, 1960, 124, 10, True)
        orange_(a, 350, 2040, 110, 30, True)
    d.art('Oranges', grove, 0, seed=7)
    d.lines(CW / 2, 640, (('COME FOR A LONG LUNCH', SANS, 42, green, .26, 70), ('Eva & Marco', EDIT_IT, 230, rust, 0, 20), ('are getting married', EDIT, 100, green, 0, 80), ('Saturday, 5 June, at one o’clock', GARAMOND, 74, green, 0, 26),
                          ('under the orange trees of Villa Rosa', GARAMOND_IT, 70, green, 0, 60), ('Please answer until April', SANS, 40, rust, .08, 0)), maxw=1120)
    d.save('card', 'orange-invitation', 300)


@design
def orange_menu():
    d = Board(MENU, '#fff8e8')
    green, rust = '#3f5a38', '#d2601a'
    mw, mh = MENU

    def grove(a):
        citrus_branch(a, [(-60, 300), (300, 180), (680, 240)], ((.46, 130, 1), (.8, 96, 1)), 130)
        citrus_branch(a, [(mw + 60, 260), (900, 130), (640, 90)], ((.4, 120, -1),), 130)
        citrus_branch(a, [(-60, mh - 220), (240, mh - 110), (620, mh - 130)], ((.4, 124, -1), (.74, 100, -1)), 130)
        citrus_branch(a, [(mw + 60, mh - 300), (940, mh - 150), (680, mh - 70)], ((.44, 130, 1),), 130)
        orange_(a, 640, mh - 40, 100, 0, True)
    d.art('Oranges', grove, 0, seed=12)
    rows = [('Menu', EDIT_IT, 260, rust, 0, 90)]
    for title, dishes in (('TO BEGIN', ('Warm bread, olives, oil', 'Fennel and orange salad')), ('AND THEN', ('Sea bass from the grill', 'Potatoes with rosemary')), ('AND SWEET', ('Orange cake, cream', 'Coffee, and something stronger'))):
        rows.append((title, SANS, 38, rust, .3, 40))
        rows += [(dish, GARAMOND, 68, green, 0, 26 if i == 0 else 90) for i, dish in enumerate(dishes)]
    d.lines(mw / 2, 560, rows, maxw=980)
    d.save('card', 'orange-menu', 300)


@design
def orange_thanks():
    d = Board(WIDE_CARD, '#f08a24')
    cream = '#fff6e0'

    def grove(a):
        for x, y, s, cut in ((180, 180, 210, True), (1920, 260, 240, False), (240, 1330, 250, False), (1880, 1330, 210, True), (1060, 1500, 170, True), (1000, -20, 160, False)):
            if not cut:
                for t in (200, 250, 300):
                    a.leaf(x, y - s * .7, t, 210, '#4d6b3c', .4)
            orange_(a, x, y, s, a.r.uniform(-20, 20), cut, '#e0701a')
        for x, y, t in ((560, 1330, -20), (1560, 1380, 200), (560, 130, 20), (1560, 140, 165)):
            a.sprig([(x, y), polar(x, y, t, 160), polar(x, y, t - 12, 310)], '#4d6b3c', 120, 7, .4, 50, thick=8)
            blossom(a, *polar(x, y, t, 60), 60)
    d.art('Oranges', grove, 0, seed=3)
    d.ink('Thank you', EDIT_IT, 430, cream, 1050, 420, letters=-.02)
    d.ink('for coming, for dancing, and for the toaster', EDIT, 92, cream, 1050, 900, maxw=1360)
    d.ink('EVA & MARCO', SANS, 54, cream, 1050, 1070, letters=.3)
    d.save('card', 'orange-thank-you', 300)


# ---- figs ----

@design
def fig_dinner():
    d = Board(CARD, '#f1e6d6')
    plum, green = '#4a2543', '#56683f'

    def table(a):
        for x, y, t, s in ((150, 330, 30, 330), (1360, 300, 160, 340), (420, 150, 70, 270), (1080, 130, 110, 280), (180, 1830, -40, 330), (1330, 1850, 215, 340), (480, 2010, -75, 270), (1010, 2030, 255, 280)):
            fig_leaf(a, x, y, t, s, a.r.choice(('#5f7a4c', '#6f8a55', '#4d6842')))
        for x, y, s, cut, t in ((300, 390, 130, False, -24), (560, 230, 112, True, 12), (1200, 380, 136, True, 24), (930, 210, 108, False, -10), (300, 1720, 132, True, 200), (560, 1890, 116, False, 160), (1190, 1730, 136, False, 206), (930, 1920, 112, True, 170)):
            fig(a, x, y, s, cut, t)
        for p in ([(690, 330), (800, 400), (890, 380)], [(700, 1780), (790, 1720), (880, 1740)]):
            a.berries(p, '#7a2f4a', green, 9, 15)
    d.art('Figs', table, 0, seed=6)
    d.lines(CW / 2, 660, (('AN AUTUMN DINNER', SANS, 42, green, .3, 70), ('Figs, wine', PLAY_IT, 170, plum, 0, 24), ('& good company', PLAY_IT, 130, plum, 0, 90), ('Friday, 26 September, at seven', GARAMOND, 74, plum, 0, 26), ('Irina’s long table, 12 Hill Road', GARAMOND_IT, 70, plum, 0, 60),
                          ('Bring a story instead of a gift', SANS, 40, green, .06, 0)), maxw=1080)
    d.save('card', 'fig-dinner', 300)


# ---- the sea ----

@design
def shell_wedding():
    d = Board(CARD, '#f6f3ec')
    navy, coral_ = '#24485c', '#d9775a'

    def sea(a):
        for x, y, s, t in ((90, 330, 120, -60), (CW - 90, 330, 120, -120), (90, 1800, 120, 50), (CW - 90, 1800, 120, 130)):
            coral(a, x, y, s, '#e5a08a', t)
        for x, y, s, c, t in ((290, 190, 130, '#f0b9a0', -24), (1210, 190, 130, '#f0b9a0', 24), (560, 130, 92, '#f3d9b8', 8), (950, 130, 92, '#e8a9a0', -10), (300, 1930, 134, '#e8a9a0', 204), (1200, 1930, 134, '#f3d9b8', 156), (640, 2010, 90, '#f0b9a0', 176), (880, 2010, 90, '#f0b9a0', 190)):
            shell(a, x, y, s, c, t)
        starfish(a, 750, 200, 96, '#e98a5a', 12)
        starfish(a, 160, 620, 74, '#f0b26a', -16)
        starfish(a, 1350, 1500, 78, '#e98a5a', 20)
        spiral_shell(a, 1350, 640, 104, turn=26)
        spiral_shell(a, 150, 1490, 104, turn=-150)
        spiral_shell(a, 460, 1890, 84, turn=100)
        spiral_shell(a, 1050, 1890, 84, turn=-100)
        for i in range(46):
            t = a.r.random()
            y = a.r.choice((a.r.uniform(60, 420), a.r.uniform(1700, 2060)))
            a.dot(a.r.uniform(60, CW - 60), y, a.r.uniform(4, 10), a.r.choice(('#c9dde0', '#e8d2b4', '#9fc4cc')))
    d.art('Shells', sea, 0, seed=10)
    d.lines(CW / 2, 560, (('BAREFOOT IF YOU LIKE', SANS, 42, coral_, .28, 70), ('Sofia', VIBES, 270, navy, 0, 0), ('& Daniel', VIBES, 270, navy, 0, 70), ('are getting married by the sea', GARAMOND_IT, 78, navy, 0, 64), ('SATURDAY, 3 JULY · 6 PM', SANS, 48, navy, .16, 30),
                          ('The white chapel, then the beach', GARAMOND, 70, navy, 0, 0)), maxw=1080)
    d.save('card', 'shell-wedding', 300)


# ---- summer, tea, honey, autumn ----

@design
def cherry_picnic():
    d = Board(CARD, '#fdf3ea')
    red, green = '#b5182c', '#4d6b3c'

    def tree(a):
        gingham_ = 75
        for i in range(int(CW / gingham_) + 1):
            box(a, i * gingham_ * 2, CH - 450, gingham_, 460, '#e58a92', opacity=.55)
        for j in range(4):
            box(a, 0, CH - 450 + j * gingham_ * 2, CW, gingham_, '#e58a92', opacity=.55)
        a.sprig([(-40, 160), (420, 110), (900, 190)], green, 160, 12, .42, 56, thick=14)
        a.sprig([(CW + 40, 90), (1220, 170), (980, 150)], '#5d7a45', 150, 9, .42, 56, thick=12)
        for x, y, s, t in ((230, 480, 66, 6), (470, 420, 58, -8), (760, 520, 64, 4), (1010, 420, 58, 10), (1270, 500, 66, -6)):
            cherries(a, x, y, s, turn=t)
        for x, y, s, t in ((330, 1950, 74, 30), (1150, 1960, 78, -26)):
            cherries(a, x, y, s, turn=t)
        for x, y in ((120, 330), (620, 290), (1390, 300), (890, 330)):
            blossom(a, x, y, 52, '#fff6f2')
    d.art('Cherries', tree, 0, seed=4)
    d.lines(CW / 2, 650, (('Cherry', SURF, 290, red, 0, 0), ('PICNIC', SOFT, 210, red, .02, 60), ('Sunday, 16 June, from noon', GROT, 66, green, 0, 30), ('The big tree behind the house', GROT_TEXT, 60, green, 0, 44), ('Bring a blanket and a bowl', SURF, 80, red, 0, 0)), maxw=1160)
    d.save('card', 'cherry-picnic', 300)


@design
def tea_with_grandma():
    d = Board(CARD, '#e4ecdf')
    wine, green = '#7a2c40', '#4c6349'
    d.frame(scallop(110, 110, CW - 220, CH - 220, 92), '#fdfaf2', 0, 'Label', '#fdfaf2')

    def tea(a):
        for side in (0, 1):
            def corner():
                for p in ([(120, 620), (170, 380), (330, 230)], [(160, 220), (400, 170), (620, 200)]):
                    a.sprig(p, '#7f9a6a', 96, 9, .36, 46, thick=7)
                a.rose(280, 290, 128, '#e58a96')
                a.ranunculus(460, 220, 84, '#f3c0a8')
                a.rose(190, 470, 86, '#f3b9bd')
                a.daisy(370, 420, 62)
                a.bud(600, 190, 66, '#e58a96', 8, '#7f9a6a')
            if side:
                a.group(corner, 'translate(%d 0) scale(-1 1)' % CW)
            else:
                corner()
        teacup(a, CW / 2, 1620, 250)
        for dx in (-60, 0, 60):
            a.line([(CW / 2 + dx, 1440), (CW / 2 + dx - 24, 1370), (CW / 2 + dx + 20, 1300), (CW / 2 + dx - 6, 1240)], 12, 6, '#d6ddd0')
    d.art('Tea', tea, 0, seed=8)
    d.lines(CW / 2, 640, (('Tea at four', EDIT_IT, 230, wine, 0, 50), ('for Grandma’s eightieth', EDIT, 100, green, 0, 60), ('Sunday, 11 May · Rose Street 8', GARAMOND, 66, green, 0, 0)), maxw=1000)
    d.save('card', 'tea-at-four', 300)


@design
def honey_label():
    d = Board((1500, 1050), '#fdf0cf')
    brown, amber = '#4a2c12', '#e39a1e'

    def hive(a):
        r = 74
        for i in range(-1, 14):
            for j in range(-1, 9):
                x, y = i * r * 1.732 + (r * .866 if j % 2 else 0), j * r * 1.5
                if abs(x - 750) < 560 and abs(y - 525) < 380:
                    continue
                c = a.r.choice((amber, '#f0b63a', '#f7cf6a', '#fbe3a0', '#fdf0cf'))
                a.path('M' + 'L'.join('%.1f %.1f' % polar(x, y, k * 60 + 30, r * .95) for k in range(6)) + 'Z', c)
        a.path(notched(190, 150, 1120, 750, 70), '#fffaf0', brown, 6)
        a.path(notched(214, 174, 1072, 702, 62), 'none', amber, 3)
        for x, y, s, t in ((330, 300, 62, 12), (1190, 760, 66, 196), (1160, 280, 46, -160)):
            bee(a, x, y, s, t)
        stroke(a, [(400, 312), (480, 350), (540, 300), (500, 262), (470, 310), (560, 360)], brown, 4, dash='2 14')
        for s in (1, -1):
            a.sprig([(750 + s * 60, 806), (750 + s * 190, 790), (750 + s * 330, 812)], '#7f8f4e', 58, 8, .34, 44, thick=5)
        a.daisy(750, 806, 46)
    d.art('Honeycomb', hive, 0, seed=2)
    d.ink('Honey', SOFT, 250, brown, 750, 300)
    d.ink('from linden trees, and 40 000 bees', EDIT_IT, 66, amber, 750, 590, maxw=940)
    d.ink('500 G · SUMMER 2027 · HILL ROAD 8', SANS, 32, brown, 750, 690, letters=.14)
    d.save('business', 'honey-label', 300)


@design
def forest_party():
    d = Board(CARD, '#233a30')
    cream, amber = '#f7ecd2', '#f0b04a'

    def forest(a):
        glow(a, CW / 2, 900, 1000, '#4d6b50', .8)
        for p, s in (([(40, 2140), (70, 1700), (190, 1330)], 130), ([(200, 2140), (260, 1830), (400, 1600)], 110), ([(CW - 40, 2140), (CW - 80, 1700), (CW - 200, 1330)], 130), ([(CW - 210, 2140), (CW - 270, 1830), (CW - 410, 1600)], 110)):
            a.fern(p, a.r.choice(('#5f8a5c', '#4d7a52', '#7a9a5e')), s, 22, 9)
        for x, y, s, c, dots_ in ((420, 2030, 210, '#c8432b', '#fff3df'), (610, 2060, 140, '#d98a3a', None), (1070, 2030, 230, '#c8432b', '#fff3df'), (890, 2060, 130, '#b5653a', None), (250, 2070, 120, '#d98a3a', None), (1270, 2070, 130, '#e0a050', None)):
            mushroom(a, x, y, s, c, dots_)
        for i in range(60):
            x = a.r.uniform(0, CW)
            a.line([(x, 2140), (x + a.r.uniform(-14, 14), 2080), (x + a.r.uniform(-40, 40), 2140 - a.r.uniform(60, 170))], 12, 3, a.r.choice(('#3f6647', '#5f8a5c')))
        for x, y, r in ((230, 420, 14), (1290, 520, 18), (170, 900, 12), (1340, 980, 14), (420, 230, 10), (1090, 250, 14), (330, 1280, 12), (1180, 1260, 11)):
            glow(a, x, y, r * 6, '#ffe08a', .8)
            disc(a, x, y, r * .6, '#fff3c0')
        for p in ([(-30, 260), (260, 180), (520, 60)], [(CW + 30, 260), (CW - 260, 180), (CW - 520, 60)]):
            a.sprig(p, '#5f8a5c', 120, 11, .42, 50, thick=10)
    d.art('Forest', forest, 0, seed=9)
    d.lines(CW / 2, 470, (('A PARTY IN THE', SANS, 46, amber, .3, 40), ('Forest', SURF, 340, cream, 0, 70), ('Matei is turning six', SOFT_IT, 110, amber, 0, 70), ('Saturday, 21 September, 3 pm', GROT, 64, cream, 0, 28), ('The hut by the old oak', GROT_TEXT, 60, cream, 0, 60), ('Rubber boots, please', SURF, 84, amber, 0, 0)), maxw=1080)
    d.save('card', 'forest-party', 300)


@design
def sunflower_card():
    d = Board(CARD, '#cfe4ee')
    brown, amber = '#4a2c14', '#e8941a'

    def field(a):
        cloud(a, 330, 330, 210, '#ffffff')
        cloud(a, 1180, 230, 170, '#ffffff')
        hills(a, 1700, 40, '#a9c27a', 3)
        hills(a, 1840, 30, '#8fb060', 4, phase=2)

        def flower(x, y, s, tilt):
            a.stem(x + tilt * 40, 2160, x, y, -tilt * .05, '#5d7a45', 26, 20)
            for k, t in ((.35, 1), (.55, -1), (.74, 1)):
                px, py = x + tilt * 40 * k, y + (2160 - y) * k
                a.leaf(px, py, -20 if t > 0 else 200, s * 1.25, '#6b8a4c', .62)
            for ring, (n, r, c) in enumerate(((20, 1.0, '#e8961e'), (20, .9, '#f5b52a'), (18, .76, '#fbc94a'))):
                a.petals(x, y, n, s * .3, s * r, .24, c, ring * 9 + a.r.uniform(0, 9), 0, .96, tilt * 8, dark(c, .2))
            a.shape([polar(x, y, k * 40, s * .42) for k in range(9)], '#5a3216')
            a.shape([polar(x, y, k * 40, s * .24) for k in range(9)], '#3a1e0c')
            for i in range(90):
                t = i * 137.5
                q = polar(x, y, t, s * .41 * (i / 90) ** .5)
                a.dot(*q, s * .014, '#c98a3a' if i > 40 else '#8a5a2a', .9)
        flower(290, 1370, 230, -1)
        flower(1210, 1330, 240, 1)
        flower(740, 1500, 290, 0)
        flower(520, 1790, 180, -1)
        flower(1010, 1830, 190, 1)
        bee(a, 1010, 1090, 52, 12)
    d.art('Sunflowers', field, 0, seed=5)
    d.ink('You are', SURF, 210, brown, CW / 2, 420)
    d.ink('SUNSHINE', SOFT, 260, amber, CW / 2, 660, fit=1200)
    d.ink('even on Mondays', SURF, 110, brown, CW / 2, 890)
    d.save('card', 'sunshine', 300)


@design
def eighth_of_march():
    d = Board(CARD, '#fbf3d3')
    green, plum = '#5a7048', '#6a3a5a'

    def mimosa(a):
        def branch(p, n=11):
            a.line(p, 9, 4, green)
            spots = along_(p, 100)
            for i in range(n):
                x, y, t = spots[int(8 + 88 * i / n)]
                side = 1 if i % 2 else -1
                q = [(x, y), polar(x, y, t + side * 46, 110), polar(x, y, t + side * 34, 210)]
                a.fern(q, a.r.choice((green, '#7a905c')), 30, 13, 3)
                b = [(x, y), polar(x, y, t - side * 40, 80), polar(x, y, t - side * 30, 170)]
                a.line(b, 5, 3, green)
                for k in range(11):
                    u = along_(b, 10)[min(10, 2 + k)][:2] if k < 9 else b[-1]
                    v = polar(*u, a.r.uniform(0, 360), a.r.uniform(6, 34))
                    s = a.r.uniform(17, 27)
                    c = a.r.choice(('#ffd23f', '#f7c12a', '#ffe06a', '#f0b41e'))
                    a.dot(*v, s, c)
                    a.dot(v[0] - s * .25, v[1] - s * .3, s * .4, light(c, .5), .8)
        branch([(CW / 2 - 30, 1420), (420, 980), (260, 420)])
        branch([(CW / 2 + 20, 1420), (860, 900), (1080, 330)])
        branch([(CW / 2, 1420), (690, 960), (680, 260)], 12)
        branch([(CW / 2 + 40, 1420), (1080, 1120), (1330, 760)], 9)
        branch([(CW / 2 - 40, 1420), (330, 1160), (130, 860)], 9)
        for dx in (-40, -12, 18, 44):
            a.line([(CW / 2 + dx * .4, 1400), (CW / 2 + dx * 1.6, 1640)], 13, 10, green)
        a.bow(CW / 2, 1440, 170, '#e58a96', .9)
    d.art('Mimosa', mimosa, 0, seed=11)
    d.ink('For you, on 8 March', EDIT_IT, 150, plum, CW / 2, 1740, maxw=1300)
    d.ink('AND ON THE OTHER 364 DAYS TOO', SANS, 40, plum, CW / 2, 1930, letters=.2)
    d.save('card', 'eighth-of-march', 300)
