# Draws the templates for posts, stories, posters and cards that are not about weddings.
# Run it like make-templates.py, with MAKE_TEMPLATES set to the path of this file. ONLY=a,b draws only these.
#
# Each of them has one strong idea, two typefaces at most and few colors, as in good posters that people
# made. All drawings are made here from shapes.
"""exports: the files of the list at the end
used_by: nobody, the results are committed
related: studio-page.py, botanica.py, meson.build, ready_designs.py, app/widgets/gimpdesigns.c
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio templates | created
"""

import os

with open(os.path.join(os.path.dirname(os.path.abspath(os.environ['MAKE_TEMPLATES'])), 'studio-page.py')) as _f:
    exec(_f.read())


# ---- shapes ----

def rays(a, x, y, n, inner, outer, color, width=.5):
    for i in range(n):
        t = i * 360 / n
        half = 180 / n * width
        p = [polar(x, y, t - half, inner), polar(x, y, t - half, outer), polar(x, y, t + half, outer),
             polar(x, y, t + half, inner)]
        a.path('M%.1f %.1fL%.1f %.1fL%.1f %.1fL%.1f %.1fZ' % tuple(v for q in p for v in q), color)


def burst(x, y, n, inner, outer):
    """A price badge with many corners."""
    p = [polar(x, y, i * 180 / n, outer if i % 2 else inner) for i in range(2 * n)]
    return 'M' + 'L'.join('%.1f %.1f' % q for q in p) + 'Z'


def flower_shape(x, y, n, r, deep=.24):
    """A soft flower from one line, like cut from paper."""
    p = []
    for i in range(n * 6):
        t = i * 360 / (n * 6)
        p.append(polar(x, y, t, r * (1 - deep + deep * math.cos(math.radians(t * n)))))
    return smooth(p, True)


def star(x, y, r, inner=.38, n=4):
    p = [polar(x, y, i * 180 / n - 90, r if i % 2 == 0 else r * inner) for i in range(2 * n)]
    return 'M' + 'L'.join('%.1f %.1f' % q for q in p) + 'Z'


def gingham(a, x, y, w, h, size, color):
    """Checked cloth: stripes both ways that are darker where they cross."""
    for i in range(int(w / size / 2) + 1):
        a.path('M%.1f %.1fh%.1fv%.1fh-%.1fZ' % (x + 2 * i * size, y, min(size, w - 2 * i * size), h,
                                                 min(size, w - 2 * i * size)), color, opacity=.5)
    for i in range(int(h / size / 2) + 1):
        a.path('M%.1f %.1fh%.1fv%.1fh-%.1fZ' % (x, y + 2 * i * size, w, min(size, h - 2 * i * size), w), color,
               opacity=.5)


def cloud(a, x, y, s, color):
    p = [(-1, .32), (-1.02, .05), (-.74, -.1), (-.62, -.42), (-.24, -.42), (.02, -.62), (.38, -.46), (.5, -.2), (.86, -.16),
         (1.0, .12), (.9, .32), (0, .36)]
    a.shape([(x + u * s, y + v * s) for u, v in p], color)


def cut_leaf(a, x, y, angle, length, color, n=6):
    """A leaf with long round fingers, from one piece of paper."""
    p = []
    for side in (-1, 1):
        half = []
        for i in range(n):
            t = (i + .5) / n
            px, py = polar(x, y, angle, length * t)
            far = length * .42 * math.sin(math.pi * (.16 + .74 * t))
            turn = angle + side * (64 - 34 * t)
            half += [polar(*polar(x, y, angle, length * (t - .36 / n)), turn, far * .22),
                     polar(*polar(px, py, turn, far), angle - side * 0, -length * .035),
                     polar(*polar(px, py, turn, far * 1.04), angle, length * .035),
                     polar(*polar(x, y, angle, length * (t + .36 / n)), turn, far * .22)]
        p += half if side < 0 else half[::-1]
        if side < 0:
            p.append(polar(x, y, angle, length * 1.04))
    p.append((x, y))
    a.shape(p, color)


def cake(a, x, y, k, ink, w, fills):
    """Three floors, drawn with a pen. x, y is the middle of its foot."""
    top = y
    for i, (half, high) in enumerate(((210, 120), (150, 110), (92, 100))):
        half, high = half * k, high * k
        a.path('M%.1f %.1fV%.1fQ%.1f %.1f %.1f %.1fV%.1fQ%.1f %.1f %.1f %.1fZ' % (
            x - half + 8 * k, top + 6 * k, top - high + 6 * k, x + 6 * k, top - high - 12 * k, x + half + 8 * k, top - high + 6 * k,
            top + 6 * k, x + 6 * k, top + 26 * k, x - half + 8 * k, top + 6 * k), fills[i % len(fills)])
        a.line([(x - half, top - high), (x - half, top)], w, w, ink)
        a.line([(x + half, top - high), (x + half, top)], w, w, ink)
        a.line([(x - half, top), (x, top + 18 * k), (x + half, top)], w, w, ink)
        a.path('M%.1f %.1fa%.1f %.1f 0 1 0 %.1f 0a%.1f %.1f 0 1 0 -%.1f 0' % (
            x - half, top - high, half, 16 * k, 2 * half, half, 16 * k, 2 * half), 'none', ink, w)
        n = 5 - i
        for j in range(n):
            u0, u1 = -half + 2 * half * j / n, -half + 2 * half * (j + 1) / n
            a.line([(x + u0, top - high + 26 * k), (x + (u0 + u1) / 2, top - high + 58 * k), (x + u1, top - high + 26 * k)],
                   w * .7, w * .7, ink)
        top -= high - 4 * k
    for dx, h in ((-46, 74), (0, 96), (46, 74)):
        a.line([(x + dx * k, top + 2), (x + dx * k, top - h * k)], w * 1.3, w * 1.2, ink)
        a.shape([(x + dx * k, top - h * k - 4), (x + (dx - 9) * k, top - (h + 20) * k), (x + dx * k, top - (h + 46) * k),
                 (x + (dx + 9) * k, top - (h + 20) * k)], '#f2a33c')


def loaf(a, x, y, k, crust, ink):
    a.shape([(x - 250 * k, y + 40 * k), (x - 230 * k, y - 60 * k), (x - 120 * k, y - 130 * k), (x + 30 * k, y - 142 * k),
             (x + 170 * k, y - 110 * k), (x + 252 * k, y - 30 * k), (x + 236 * k, y + 56 * k), (x + 90 * k, y + 88 * k),
             (x - 120 * k, y + 86 * k)], crust)
    a.shape([(x - 250 * k, y + 40 * k), (x - 120 * k, y + 86 * k), (x + 90 * k, y + 88 * k), (x + 236 * k, y + 56 * k),
             (x + 246 * k, y + 6 * k), (x + 60 * k, y + 46 * k), (x - 140 * k, y + 44 * k), (x - 246 * k, y - 10 * k)],
            dark(crust, .22), opacity=.75)
    for i in range(4):
        u = -140 + i * 98
        a.shape([(x + (u - 36) * k, y + 8 * k), (x + (u - 10) * k, y - 62 * k), (x + (u + 52) * k, y - 112 * k),
                 (x + (u + 24) * k, y - 40 * k)], light(crust, .62))
    for i in range(26):
        a.dot(x + a.r.uniform(-200, 200) * k, y + a.r.uniform(-90, 40) * k, 3.4 * k, '#fff6e4', .75)


def balloon(a, x, y, s, color, ink='#4a4458'):
    a.line([(x, y + s * 1.18), (x + s * .12, y + s * 1.9), (x - s * .1, y + s * 2.7)], 4, 3, ink)
    a.shape([(x, y - s), (x + s * .62, y - s * .72), (x + s * .84, y), (x + s * .5, y + s * .72), (x, y + s * 1.1),
             (x - s * .5, y + s * .72), (x - s * .84, y), (x - s * .62, y - s * .72)], color)
    a.shape([(x - s * .12, y + s * 1.08), (x, y + s * 1.02), (x + s * .12, y + s * 1.08), (x + s * .15, y + s * 1.24), (x - s * .15, y + s * 1.24)],
            dark(color, .15))
    a.line([(x - s * .52, y - s * .12), (x - s * .44, y - s * .46), (x - s * .2, y - s * .7)], s * .09, s * .07, light(color, .55))


# ---- posts, 4:5 ----

def bakery():
    d = Page(POST, '#f7e7cb')
    red, brown = '#c8452f', '#4a2a1c'
    d.art('Cloth', lambda a: gingham(a, 0, 0, 1080, 1350, 45, '#eab39b'), 0)
    d.frame(scallop(110, 110, 860, 1130, 86), '#fffaf0', 0, 'Label', '#fffaf0')
    d.words('STILL WARM', SANS, 34, red, 540, 170, letters=.34)
    d.words('Good\nbread', SOFT, 224, red, 540, 215, spacing=-.32, letters=-.02)
    d.art('Bread', lambda a: loaf(a, 540, 850, 1.10, '#c98647', brown), 1.6, seed=3)
    d.words('every morning, from seven', SOFT_IT, 58, brown, 540, 985)
    d.words('YOUR BAKERY · 12 MAIN STREET', SANS, 28, brown, 540, 1085, letters=.24)
    d.save('instagram-post', 'good-bread')


def new_in():
    d = Page(POST, '#d7ff3e')
    ink = '#16161d'
    d.words('new', GROT, 520, ink, 40, -120, 'left', letters=-.05)
    d.photo(70, 430, 940, 700, '#b9e01f', '#7f9c0c')
    d.art('Badge', lambda a: a.path(burst(880, 440, 16, 128, 160), '#ff4f2e'), 0)
    d.words('JUST\nIN', GROT, 62, '#ffffff', 880, 362, spacing=-.18, turn=-10)
    d.words('The canvas bag', GROT, 74, ink, 70, 1150, 'left', letters=-.02)
    d.words('Four colors, one size, a lot of pockets', GROT_TEXT, 36, ink, 72, 1244, 'left')
    d.words('39 €', GROT, 74, ink, 1010, 1150, 'right')
    d.save('instagram-post', 'new-in')


def spring_sale():
    d = Page(POST, '#fbeee6')
    rose, green, wine = '#e58a86', '#7f9168', '#7a2438'

    def flowers(a):
        r = a.r
        spots = []
        for i in range(17):
            t = i / 17 * 360
            spots.append((540 + math.cos(math.radians(t)) * 500, 675 + math.sin(math.radians(t)) * 640, t))
        for x, y, t in spots:
            for k in range(2):
                b = t + 180 + r.uniform(-75, 75)
                p = [(x, y), polar(x, y, b, 90), polar(*polar(x, y, b, 90), b + r.uniform(-30, 30), 90)]
                a.sprig(p, mix(green, '#a7b98a', r.random()), 64, 7, .32, 44, thick=5)
        for i, (x, y, t) in enumerate(spots):
            kind, size = i % 5, r.uniform(.86, 1.12)
            if kind == 0:
                a.rose(x, y, 118 * size, rose)
            elif kind == 1:
                a.anemone(x, y, 100 * size, '#fff8f2', '#3a2b3d')
            elif kind == 2:
                a.ranunculus(x, y, 96 * size, '#f3b98f')
            elif kind == 3:
                a.cosmos(x, y, 98 * size, '#d9729a')
            else:
                a.daisy(x, y, 74 * size)
    d.art('Flowers', flowers, seed=5)
    d.words('THE', GARAMOND, 46, wine, 540, 385, letters=.4)
    d.words('Spring', EDIT_IT, 230, wine, 540, 405, letters=-.02)
    d.words('SALE', EDIT, 220, wine, 540, 632, letters=.02)
    d.words('30% OFF UNTIL SUNDAY', SANS, 32, wine, 540, 890, letters=.16)
    d.words('yourshop.com', EDIT_IT, 50, wine, 540, 940)
    d.save('instagram-post', 'spring-sale')


def ink_quote():
    d = Page(POST, '#f3b8a5')
    ink = '#3a1f2b'

    def flower(a):
        a.line([(835, 1360), (800, 1150), (850, 985)], 9, 8, ink)
        a.ink_leaf(808, 1190, -150, 190, ink, 8, '#e98a77')
        a.ink_leaf(812, 1130, -30, 180, ink, 8, '#e98a77')
        a.ink_flower(850, 900, 175, ink, 9, '#fff1e6', .86, -8)
    d.art('Flower', flower, seed=9)
    d.words('Do it slowly,\nbut do it.\nThen do it\nagain.', EDIT, 178, ink, 80, 90, 'left', spacing=-.22, letters=-.02)
    d.rect(84, 1130, 90, 4, ink, 'Line')
    d.words('Write who said it', EDIT_IT, 50, ink, 84, 1155, 'left')
    d.save('instagram-post', 'ink-quote')


def tips():
    d = Page(POST, '#2b3bff')
    d.words('5', GROT, 900, '#ffd6f0', 780, -205, letters=-.05)
    d.art('Squiggle', lambda a: a.line([(70, 250), (150, 170), (230, 250), (310, 170), (390, 250), (470, 170)], 22, 22, '#ff5c3a'), 0)
    d.words('small habits\nfor calmer\nmornings', GROT, 146, '#ffffff', 66, 690, 'left', spacing=-.2, letters=-.03)
    d.words('Save this for tomorrow', GROT_TEXT, 40, '#ffd6f0', 72, 1235, 'left')
    d.frame('M880 1262H995M950 1217L997 1262L950 1307', '#ffffff', 11, 'Arrow')
    d.save('instagram-post', 'five-tips')


def testimonial():
    d = Page(POST, '#e4ecdf')
    green = '#21443a'
    d.frame('M90 90H990V1130Q990 1190 930 1190H420L330 1290L300 1190H150Q90 1190 90 1130Z', '#fffdf6', 0, 'Bubble', '#fffdf6')
    d.art('Stars', lambda a: [a.path(star(205 + i * 86, 245, 40, .42, 5), '#e8a23a') for i in range(5)], 0)
    d.words('“I came for one\ncandle and left\nwith four. No\nregrets at all.”', SOFT_IT, 116, green, 165, 340, 'left', spacing=-.12)
    d.words('Maria P.', GROT, 50, green, 165, 1010, 'left')
    d.words('CUSTOMER SINCE LAST TUESDAY', SANS, 26, green, 167, 1080, 'left', letters=.2)
    d.save('instagram-post', 'happy-customer')


def lemonade():
    d = Page(POST, '#fff6d8')
    blue = '#24509c'

    def lemons(a):
        for x, y, s, turn, cut in ((930, 190, 300, 30, False), (690, 90, 220, -20, True), (1010, 480, 210, 0, True),
                                   (120, 1240, 280, -30, False), (360, 1290, 210, 0, True), (1000, 1215, 250, 110, False),
                                   (760, 1300, 190, 10, True)):
            for b in (turn - 60, turn - 100):
                if not cut:
                    a.leaf(*polar(x, y, turn + 180, s * .45), b + 200, s * .62, '#5f8a4e', .4)
            a.lemon(x, y, s, '#f4c83c', turn, cut)
    d.art('Lemons', lemons, seed=4)
    d.words('Lemonade', EDIT_IT, 210, blue, 60, 215, 'left', letters=-.03)
    d.words('for four, or for one very hot day', EDIT, 48, blue, 68, 455, 'left')
    y = 570
    for what, much in (('Lemons', '6'), ('Honey', '4 spoons'), ('Mint', 'a handful'), ('Cold water', '1 liter'), ('Ice', 'plenty')):
        d.words(what, EDIT, 66, blue, 68, y, 'left')
        d.words(much, EDIT_IT, 66, blue, 800, y, 'right')
        d.rect(68, y + 84, 732, 3, blue, 'Line')
        y += 104
    d.save('instagram-post', 'lemonade')


def hiring():
    d = Page(POST, '#ff6a3d')

    def shapes(a):
        colors = ('#1f1a17', '#ffd9e6', '#fff3df', '#8ad0b1')
        for i in range(4):
            for j in range(2):
                x, y, s = i * 270, 810 + j * 270, 270
                back, front = colors[(i + j) % 4], colors[(i + j + 2) % 4]
                a.path('M%d %dh%dv%dh-%dZ' % (x, y, s, s, s), back)
                kind = (i * 3 + j * 2) % 5
                if kind == 0:
                    a.path('M%d %da135 135 0 1 0 270 0a135 135 0 1 0 -270 0' % (x, y + 135), front)
                elif kind == 1:
                    a.path('M%d %dA270 270 0 0 1 %d %dH%dZ' % (x, y, x + s, y + s, x), front)
                elif kind == 2:
                    a.path(flower_shape(x + 135, y + 135, 8, 122, .22), front)
                    a.path('M%d %da34 34 0 1 0 68 0a34 34 0 1 0 -68 0' % (x + 101, y + 135), back)
                elif kind == 3:
                    a.path('M%d %dA135 135 0 0 1 %d %dZM%d %dA135 135 0 0 1 %d %dZ' % (
                        x, y + 135, x + s, y + 135, x, y + s, x + s, y + s), front)
                else:
                    a.path(star(x + 135, y + 135, 128, .3, 4), front)
    d.art('Pattern', shapes, 0)
    d.words('Come\nwork here', GROT, 226, '#1f1a17', 60, 30, 'left', spacing=-.24, letters=-.04)
    d.words('We need a barista who smiles before nine.', GROT_TEXT, 42, '#1f1a17', 66, 600, 'left')
    d.words('jobs@yourcafe.com', GROT, 48, '#1f1a17', 66, 668, 'left')
    d.save('instagram-post', 'come-work-here')


def big_thanks():
    d = Page(POST, '#ffcfe1')
    red = '#d8262c'

    def flowers(a):
        for x, y, r, n, c in ((120, 140, 170, 7, '#ff8a3c'), (960, 200, 210, 9, '#ffe14d'), (80, 1180, 200, 8, '#5fb7ff'),
                              (900, 1210, 230, 7, '#ff8a3c'), (520, 1340, 150, 6, '#ffe14d'), (560, 40, 120, 6, '#5fb7ff')):
            a.path(flower_shape(x, y, n, r, .2), c)
            a.path('M%.1f %.1fa%.1f %.1f 0 1 0 %.1f 0a%.1f %.1f 0 1 0 -%.1f 0' % (x - r * .27, y, r * .27, r * .27, r * .54, r * .27, r * .27, r * .54), '#fff6ec')
    d.art('Flowers', flowers, 0)
    d.fit('10 000', GROT, red, 50, 330, 990, -.05)
    d.words('of you!', SOFT_IT, 210, red, 540, 640)
    d.words('Thank you for being here.\nCake is on us.', GROT_TEXT, 48, red, 540, 910)
    d.save('instagram-post', 'big-thank-you')


# ---- stories ----

def coffee_story():
    d = Page(STORY_PAGE, '#5b2333')
    cream, pink = '#f7ead9', '#f2a9b4'
    d.art('Sun', lambda a: (rays(a, 540, 1240, 28, 430, 1500, '#6d2c3e', .5),
                            a.path('M110 1240a430 430 0 1 0 860 0a430 430 0 1 0 -860 0', pink)), 0)

    def cup(a):
        for i, dx in enumerate((-90, 0, 90)):
            a.line([(540 + dx, 1010), (510 + dx, 940), (565 + dx, 870), (535 + dx, 790)], 15, 8, cream)
        a.path('M300 1090H780Q790 1370 660 1440H420Q290 1370 300 1090Z', cream)
        a.path('M780 1140Q900 1130 890 1240Q880 1340 745 1350', 'none', cream, 34)
        a.path('M300 1090a240 40 0 1 0 480 0a240 40 0 1 0 -480 0', '#4a2418')
        a.path('M230 1470H850Q840 1520 760 1520H320Q240 1520 230 1470Z', cream)
    d.art('Cup', cup, 1.5)
    d.words('First\ncoffee,', SOFT, 236, cream, 540, 130, spacing=-.3, letters=-.02)
    d.words('then everything else', SOFT_IT, 88, pink, 540, 645)
    d.words('OPEN FROM 7 · YOUR CAFÉ', SANS, 40, cream, 540, 1700, letters=.22)
    d.save('story', 'first-coffee')


def this_or_that():
    d = Page(STORY_PAGE, '#ffe9c9')
    ink = '#2b2140'
    d.words('This\nor that?', PUFF, 210, ink, 540, 100, spacing=-.2)
    y = 660
    for i, (left, right) in enumerate((('Sea', 'Mountains'), ('Tea', 'Coffee'), ('Early', 'Late'), ('Sweet', 'Salty'), ('Call', 'Text'))):
        d.rect(80, y, 440, 170, ('#ff8f6b', '#7cc6fe', '#b9a4ff', '#ffc93c', '#7ddba3')[i], 'Left', 60)
        d.rect(560, y, 440, 170, ('#7cc6fe', '#ffc93c', '#7ddba3', '#ff8f6b', '#b9a4ff')[i], 'Right', 60)
        d.words(left, PUFF, 66, ink, 300, y + 40, maxw=390)
        d.words(right, PUFF, 66, ink, 780, y + 40, maxw=390)
        y += 206
    d.words('Draw a circle and tag a friend', GROT_TEXT, 44, ink, 540, 1745)
    d.save('story', 'this-or-that')


def flash_story():
    d = Page(STORY_PAGE, '#0f0f14')
    lime = '#c9ff3d'

    def grid(a):
        for i in range(13):
            a.path('M%d 0V1920' % (i * 90), 'none', '#24242e', 2)
        for i in range(22):
            a.path('M0 %dH1080' % (i * 90), 'none', '#24242e', 2)
    d.art('Grid', grid, 0)
    d.art('Star', lambda a: a.path(star(800, 420, 330, .16, 4), '#8f6bff'), 0)
    d.words('24', GROT, 720, lime, 30, 330, 'left', letters=-.06)
    d.words('hours only', GROT, 176, '#ffffff', 60, 1110, 'left', letters=-.04)
    d.rect(64, 1370, 952, 170, lime, 'Bar', 85)
    d.words('-40% ON EVERYTHING', GROT, 74, '#0f0f14', 540, 1402, maxw=860)
    d.words('Ends tonight at midnight', GROT_TEXT, 46, '#ffffff', 540, 1610)
    d.save('story', 'only-24-hours')


# ---- posters ----

def jazz():
    d = Page(POSTER, '#12263f')
    cream, rust, gold = '#f4e4c6', '#d9542f', '#eab03e'

    def picture(a):
        a.path('M240 1130a637 637 0 1 0 1274 0a637 637 0 1 0 -1274 0', rust)
        for i in range(5):
            r = 540 - i * 96
            a.path('M%d 1130a%d %d 0 1 0 %d 0a%d %d 0 1 0 -%d 0' % (877 - r, r, r, 2 * r, r, r, 2 * r), 'none', '#12263f', 5)
        # a double bass
        a.path('M877 560C870 700 872 800 868 920C760 930 740 1050 790 1130C660 1190 640 1420 760 1500C830 1548 924 1548 994 1500'
               'C1114 1420 1094 1190 964 1130C1014 1050 994 930 886 920C882 800 884 700 877 560Z', cream)
        a.path('M856 520H898L890 1330H864Z', '#12263f')
        for side in (-1, 1):
            x = 877 + side * 76
            a.path('M%d 1180q%d 40 0 90t%d 90' % (x, side * 34, side * 6), 'none', '#12263f', 11)
        a.path('M827 1372H927', 'none', '#12263f', 12)
        for i in range(4):
            a.path('M%.1f 540V1430' % (866 + i * 7.4), 'none', gold, 2)
        a.path('M836 470Q877 430 918 470L906 545H848Z', cream)
        for y in (480, 512):
            a.path('M800 %dH954' % y, 'none', gold, 13)
        a.path('M560 1190L1290 1085', 'none', gold, 11)
        a.path('M560 1190L1290 1085', 'none', cream, 4)
    d.art('Double bass', lambda a: a.group(lambda: picture(a), 'translate(110 235) scale(.875)'), 0)
    d.fit('JAZZ', ANTON, cream, 110, -70, 1000, 0)
    d.words('in the\ncellar', SOFT_IT, 170, gold, 1650, 110, 'right', spacing=-.2)
    d.rect(110, 1850, 1534, 5, cream, 'Line')
    d.words('FRI 14 MAY', ANTON, 150, cream, 110, 1860, 'left')
    d.words('9 PM', ANTON, 150, gold, 1644, 1860, 'right')
    d.words('Ana Pop trio, late guests and red wine', SOFT_IT, 72, cream, 110, 2100, 'left')
    d.words('12 MAIN STREET, DOWN THE STAIRS · TICKETS 10 €', SANS, 38, cream, 110, 2240, 'left', letters=.14, maxw=1534)
    d.save('poster', 'jazz-night', 150)


def market():
    d = Page(POSTER, '#fdf3dc')
    green, red = '#24553d', '#dc4a33'

    def awning(a):
        n, w = 9, 1754 / 9
        for i in range(n):
            c = red if i % 2 == 0 else '#fffaf0'
            a.path('M%.1f 0H%.1fV300A%.1f %.1f 0 0 1 %.1f 300Z' % (i * w, (i + 1) * w, w / 2, w / 2, i * w), c)

    def things(a):
        def tomato(x, y, s):
            a.shape([polar(x, y, k * 45, s * (.96 if k % 2 else 1.04)) for k in range(8)], red)
            a.shape([polar(x + s * .12, y + s * .2, k * 45, s * .8) for k in range(8)], dark(red, .12), opacity=.5)
            for k in range(6):
                a.leaf(x, y - s * .78, k * 60 + 12, s * .5, '#4d8050', .3, half=False)
            a.line([(x - s * .5, y - s * .3), (x - s * .4, y - s * .5)], s * .1, s * .07, '#ffb3a0')

        def carrot(x, y, s, turn):
            for b in (-24, -8, 8, 24):
                a.sprig([(x, y), polar(x, y, turn + b, s * .4), polar(x, y, turn + b * 1.6, s * .8)], '#5f9553', s * .16, 9, .3, 44, thick=6)
            p = [polar(*polar(x, y, turn + 180, u * s), turn + 90, v * s) for u, v in (
                (-.02, -.12), (.2, -.17), (.6, -.1), (1.15, 0), (.6, .1), (.2, .17), (-.02, .12))]
            a.shape(p, '#f08a35')
            for u in (.2, .42, .64):
                q = polar(x, y, turn + 180, u * s)
                a.line([polar(*q, turn + 90, -s * .1), polar(*q, turn + 90, 0)], 5, 3, '#cf6a1c')

        def pear(x, y, s):
            a.shape([(x, y - s), (x + s * .34, y - s * .72), (x + s * .4, y - s * .2), (x + s * .74, y + s * .3), (x + s * .46, y + s * .86), (x, y + s * .94),
                     (x - s * .46, y + s * .86), (x - s * .74, y + s * .3), (x - s * .4, y - s * .2), (x - s * .34, y - s * .72)], '#c9cf5a')
            a.line([(x, y - s * .95), (x + s * .06, y - s * 1.3)], 13, 10, '#6b4a2f')
            a.leaf(x + s * .04, y - s * 1.1, -30, s * .6, '#5f9553', .4)
            a.line([(x - s * .5, y + s * .3), (x - s * .4, y), (x - s * .22, y - s * .2)], s * .07, s * .05, '#eef0a8')
        carrot(330, 1610, 330, -78)
        carrot(500, 1640, 300, -100)
        pear(1420, 1690, 190)
        tomato(760, 1730, 165)
        tomato(1090, 1750, 145)
        a.lemon(930, 1850, 260, '#f4c83c', 12)
        a.lemon(1290, 1880, 200, '#f4c83c', 0, True)
        a.shape([(110, 1905), (1644, 1905), (1560, 2150), (194, 2150)], '#d3a468')
        for i in range(1, 3):
            a.line([(150, 1905 + i * 82), (1604, 1905 + i * 82)], 7, 7, '#a97a43')
        a.path('M110 1905H1644', 'none', '#a97a43', 16)
    d.art('Awning', awning, 0)
    d.art('Vegetables', things, 2.2, seed=6)
    d.words('Saturday', SOFT, 330, green, 877, 420, letters=-.03, maxw=1560)
    d.words('MARKET', SOFT, 330, red, 877, 740, letters=-.02, maxw=1560)
    d.words('from the field, not from the freezer', SOFT_IT, 84, green, 877, 1140)
    d.words('8:00 - 13:00 · THE OLD SQUARE', SANS, 62, green, 877, 2240, letters=.14)
    d.save('poster', 'saturday-market', 150)


def flower_workshop():
    d = Page(POSTER, '#f4d7d3')
    wine, green = '#6d1f35', '#6f8560'

    def vase(a):
        stems = ((640, 760, 'rose', '#e07f78'), (900, 620, 'anemone', '#fff6ef'), (1130, 800, 'ran', '#f2ab7d'), (770, 980, 'cosmos', '#c9527f'),
                 (1010, 1010, 'rose', '#f3c1b2'), (1290, 1000, 'daisy', None), (500, 1010, 'daisy', None), (1200, 1180, 'anemone', '#b7c4e8'), (600, 1210, 'ran', '#d9546a'))
        for x, y in ((420, 760), (1330, 740), (760, 540), (1060, 560), (1420, 1050), (360, 1090)):
            mid = ((x + 877) / 2, (y + 1500) / 2 - 60)
            if x < 877:
                a.eucalyptus([(860, 1500), mid, (x, y)], '#8fa795', 84, 9)
            else:
                a.sprig([(890, 1500), mid, (x, y)], green, 120, 12, thick=8)
        for x, y, _, _ in stems:
            a.stem(877 + (x - 877) * .12, 1520, x, y, (x - 877) * .00016, green, 10, 7)
        for x, y, kind, c in stems:
            if kind == 'rose': a.rose(x, y, 185, c)
            elif kind == 'anemone': a.anemone(x, y, 165, c, '#3a2b3d')
            elif kind == 'ran': a.ranunculus(x, y, 155, c)
            elif kind == 'cosmos': a.cosmos(x, y, 160, c)
            else: a.daisy(x, y, 125)
        a.shape([(690, 1440), (1064, 1440), (1080, 1560), (1150, 1760), (1080, 1960), (877, 1990), (674, 1960), (604, 1760), (674, 1560)], '#3f63ad')
        a.shape([(980, 1450), (1064, 1440), (1080, 1560), (1150, 1760), (1080, 1960), (930, 1986), (1040, 1800), (1010, 1600)], '#2f4c8c', opacity=.8)
        a.line([(700, 1640), (877, 1680), (1054, 1640)], 16, 16, '#f4e8d6')
        a.line([(640, 1720), (877, 1770), (1114, 1720)], 16, 16, '#f4e8d6')
    d.art('Flowers', lambda a: a.group(lambda: vase(a), 'translate(26 70) scale(.97)'), 2.2, seed=12)
    d.words('Come and arrange', EDIT, 196, wine, 877, 90, maxw=1560, letters=-.02)
    d.words('some flowers', EDIT_IT, 230, wine, 877, 265, maxw=1560, letters=-.02)
    d.rect(110, 2090, 1534, 4, wine, 'Line')
    d.words('Sunday 9 May, 11:00', EDIT, 92, wine, 110, 2120, 'left')
    d.words('25 € with coffee', EDIT_IT, 92, wine, 1644, 2120, 'right')
    d.words('THE FLOWER SHOP, 12 MAIN STREET · CALL 0700 000 000', SANS, 36, wine, 877, 2300, letters=.16, maxw=1534)
    d.save('poster', 'flower-workshop', 150)


def cinema():
    d = Page(POSTER, '#1b2150')
    warm, pale = '#ffd38a', '#e9ecff'

    def scene(a):
        r = a.r
        for i in range(120):
            a.dot(r.uniform(0, 1754), r.uniform(0, 1300), r.uniform(2, 6), '#ffffff', r.uniform(.4, 1))
        for x, y, s in ((1290, 620, 26), (1500, 260, 34), (1380, 880, 22), (300, 250, 24)):
            a.path(star(x, y, s, .22, 4), warm)
        a.path('M250 590a150 150 0 1 0 190 190a122 122 0 1 1 -190 -190Z', warm)
        a.shape([(-60, 1560), (300, 1290), (700, 1420), (1150, 1240), (1560, 1380), (1840, 1300), (1840, 2600), (-60, 2600)], '#2a3372')
        a.path('M560 1770L430 2060H1324L1194 1770Z', warm, opacity=.16)
        a.path('M430 1070H1324V1690H430Z', '#0e1233')
        a.path('M455 1095H1299V1665H455Z', '#fff4d8')
        for x in (540, 1214):
            a.path('M%d 1690V1880' % x, 'none', '#0e1233', 18)
        a.shape([(-60, 1900), (400, 1800), (877, 1860), (1400, 1780), (1840, 1880), (1840, 2600), (-60, 2600)], '#141a45')
        for i in range(15):
            x, y = 130 + i * 107 + r.uniform(-12, 12), 1990 + (i % 3) * 52
            a.dot(x, y - 62, 27, '#0a0d2b')
            a.shape([(x - 48, y + 46), (x - 42, y - 14), (x, y - 38), (x + 42, y - 14), (x + 48, y + 46)], '#0a0d2b')
        a.line([(0, 940), (420, 1010), (877, 960), (1330, 1010), (1754, 930)], 5, 5, '#0a0d2b')
        for i in range(12):
            x = 70 + i * 148
            y = 948 + 40 * abs(math.sin(i * 1.1))
            a.dot(x, y + 32, 19, warm)
            a.dot(x, y + 32, 40, warm, .22)
    d.art('Night', scene, 1.5, seed=8)
    d.words('Films\nunder the stars', SOFT, 214, pale, 877, 130, spacing=-.26, letters=-.02, maxw=1580)
    d.words('TONIGHT', SANS, 40, '#1b2150', 877, 1165, letters=.4)
    d.words('Your film', SOFT_IT, 176, '#1b2150', 877, 1225, maxw=780)
    d.words('starts when it is dark', SOFT_IT, 60, '#1b2150', 877, 1475)
    d.words('EVERY FRIDAY IN JULY · CITY PARK · FREE', SANS, 52, warm, 877, 2200, letters=.14, maxw=1560)
    d.words('Bring a blanket and somebody you like', SOFT_IT, 64, pale, 877, 2290)
    d.save('poster', 'films-under-the-stars', 150)


def yoga():
    d = Page(POSTER, '#f6e3cf')
    colors = ('#f1c9a5', '#eaa57e', '#dc7c5c', '#b9504a')
    deep = '#4b2a35'

    def hills(a):
        for i, c in enumerate(colors):
            r = 760 - i * 165
            a.path('M%d 1640a%d %d 0 0 1 %d 0Z' % (877 - r, r, r, 2 * r), c)
        a.shape([(-60, 1640), (320, 1500), (780, 1590), (1240, 1480), (1840, 1610), (1840, 2560), (-60, 2560)], '#8ea38b')
        a.shape([(-60, 1830), (420, 1740), (1000, 1850), (1500, 1730), (1840, 1800), (1840, 2560), (-60, 2560)], '#5f7b6b')
        for x, y, k, f in ((90, 2000, 1.0, 1), (1660, 1960, 1.1, -1)):
            for turn in (-60, -92, -122):
                p = [(x, y), polar(x, y, turn if f > 0 else 180 - turn, 170 * k), polar(*polar(x, y, turn if f > 0 else 180 - turn, 170 * k), (turn + 14) if f > 0 else 166 - turn, 170 * k)]
                a.fern(p, '#3f5c4f', 84 * k, 14, 7)
    d.art('Hills and sun', hills, 2.0, seed=3)
    d.words('breathe', SOFT_IT, 400, deep, 877, 110, letters=-.03)
    d.words('YOGA IN THE PARK', SANS, 74, deep, 877, 590, letters=.3)
    d.words('Every Sunday at eight,\nbefore the city wakes up', SOFT_IT, 96, '#fdf3e6', 877, 1950)
    d.words('BY THE LAKE · FREE · BRING A TOWEL', SANS, 44, '#fdf3e6', 877, 2280, letters=.2)
    d.save('poster', 'yoga-in-the-park', 150)


def exhibition():
    d = Page(POSTER, '#f7f0e2')
    ink = '#1d1d1f'

    def paper(a):
        for x, y, w, h, c in ((110, 560, 740, 700, '#f2b632'), (880, 560, 764, 460, '#2f6db3'), (880, 1050, 764, 760, '#e8604c'), (110, 1290, 740, 520, '#1f7a5c')):
            a.path('M%d %dh%dv%dh-%dZ' % (x, y, w, h, w), c)
        cut_leaf(a, 480, 1235, -88, 600, '#1d2c5e', 6)
        cut_leaf(a, 940, 990, -28, 640, '#f7f0e2', 6)
        cut_leaf(a, 1262, 1780, -96, 660, '#f8c7c1', 7)
        cut_leaf(a, 160, 1770, -24, 620, '#f2b632', 6)
        a.path(flower_shape(1530, 1140, 6, 82, .28), '#f2b632')
        a.path(flower_shape(210, 660, 6, 74, .28), '#e8604c')
    d.art('Cut paper', paper, 3.0, seed=2)
    d.words('Paper', GLOOCK, 420, ink, 90, 20, 'left', letters=-.03)
    d.words('AN EXHIBITION\nOF THINGS THAT\nWERE CUT', SANS, 44, ink, 1644, 300, 'right', letters=.1)
    d.words('3 - 28 May', GLOOCK, 150, ink, 100, 1850, 'left', letters=-.02)
    d.words('City Gallery, first floor\nTuesday to Sunday, 10 - 18', EDIT, 70, ink, 104, 2090, 'left')
    d.words('Free on\nThursdays', EDIT_IT, 90, '#e8604c', 1644, 2060, 'right')
    d.save('poster', 'paper-exhibition', 150)


def festival():
    d = Page(POSTER, '#ff7a59')
    bands = ('#ffd23f', '#ff4f79', '#3bceac', '#4a2c8f')

    def waves(a):
        for i in range(8):
            y = 1130 + i * 118
            c = bands[i % 4]
            top = [(x, y + 74 * math.sin(x / 1754 * math.pi * 3 + i * .35)) for x in range(-100, 1900, 100)]
            a.path(smooth(top) + 'L1900 2600L-100 2600Z', c)
        a.path('M577 1020a300 300 0 1 0 600 0a300 300 0 1 0 -600 0', '#fff3d6')
        rays(a, 877, 1020, 22, 340, 440, '#fff3d6', .42)
        for x, c in ((-105, '#4a2c8f'), (105, '#4a2c8f')):
            a.path('M%d 985a34 46 0 1 0 68 0a34 46 0 1 0 -68 0' % (877 + x - 34), c)
        a.path('M757 1090Q877 1220 997 1090', 'none', '#4a2c8f', 22)
    d.art('Sun and waves', lambda a: a.group(lambda: waves(a), 'translate(0 70)'), 0)
    d.fit('SUMMER', PUFF, '#fff3d6', 90, 10, 1574, 0)
    d.fit('ALL DAY', PUFF, '#4a2c8f', 90, 330, 1574, 0)
    d.words('music · street food · silly games', PUFF, 84, '#fff3d6', 877, 2085, maxw=1560)
    d.words('19 JUNE, 11:00 UNTIL SUNSET', PUFF, 84, '#ffd23f', 877, 2200, maxw=1560)
    d.words('Lake Park · children come in free', GROT_TEXT, 58, '#fff3d6', 877, 2345)
    d.save('poster', 'summer-all-day', 150)


# ---- cards ----

def baby():
    d = Page(CARD, '#dfe7f2')
    navy, gold = '#33456e', '#e0ab55'

    def sky(a):
        a.path('M900 330a250 250 0 1 0 170 430a204 204 0 1 1 -170 -430Z', gold)
        for x, y, s in ((420, 330, 40), (610, 210, 26), (1180, 330, 46), (1090, 200, 24), (300, 560, 28), (1240, 690, 30), (560, 720, 22), (840, 520, 30)):
            a.path(star(x, y, s, .3, 4), gold)
            a.line([(x, 0), (x, y - s)], 2.5, 2.5, '#a9b6cf')
        for x, y, s, c in ((250, 850, 220, '#ffffff'), (1220, 900, 250, '#ffffff'), (720, 930, 200, '#f3f6fb')):
            cloud(a, x, y, s, c)
        for x, y, s in ((-20, 2010, 330), (380, 2070, 330), (800, 2060, 370), (1230, 2040, 350), (1560, 2020, 300)):
            cloud(a, x, y, s, '#ffffff')
    d.art('Moon and clouds', sky, 1.8, seed=4)
    d.stack(750, 1060, (
        ('Somebody small', SOFT_IT, 150, navy, -.01, -10),
        ('is on the way', SOFT_IT, 150, navy, -.01, 50),
        ('COME TO A BABY SHOWER FOR MIRUNA', SANS, 38, navy, .18, 30),
        ('Sunday, 7 March, at three', SOFT_IT, 66, navy, 0, 6),
        ('12 Main Street, your city', SOFT_IT, 66, navy, 0, 0)), maxw=1240)
    d.save('card', 'baby-shower', 300)


def christening():
    d = Page(CARD, '#f7f3ea')
    blue, sage, gold = '#5f7ea8', '#8d9f7d', '#b08d4f'

    def wreath(a):
        for side in (-1, 1):
            p = [polar(750, 640, 90 + side * t, 385) for t in (8, 50, 95, 140, 172)]
            a.olive(p, sage, '#6f7650', 84, 19, 6)
            for t in (30, 72, 118, 158):
                x, y = polar(750, 640, 90 + side * t, 392)
                a.petals(x, y, 5, 4, 44, .62, '#ffffff', a.r.uniform(0, 70), .03, .95, 0, '#d8d8cc')
                a.dot(x, y, 9, '#dcb35c')
        a.dove(750, 690, 215, blue, 7, '#ffffff')
        a.line([(642, 676), (590, 700), (560, 745)], 5, 4, sage)
        for t, b in ((600, 60), (580, 130), (566, 30)):
            a.leaf(t, 700 + (600 - t) * .9, b, 52, sage, .34)
    d.art('Wreath and dove', wreath, seed=6)
    d.stack(750, 1170, (
        ('THE CHRISTENING OF', GARAMOND, 42, gold, .26, 10),
        ('Matei Ioan', COPPER, 230, blue, 0, 20),
        ('Sunday, 16 May 2027, at noon', GARAMOND_IT, 66, '#4c5548', 0, 6),
        ('Church of the Holy Trinity', GARAMOND_IT, 66, '#4c5548', 0, 44),
        ('LUNCH WITH THE FAMILY AFTER THAT', GARAMOND, 38, gold, .2, 0)), maxw=1200, until=1890)
    d.save('card', 'christening', 300)


def birthday_adult():
    d = Page(CARD, '#fbe9e3')
    red = '#b3202f'
    d.art('Frame', lambda a: rough_frame(a, 80, 80, 1340, 1940, red, 9), 1.5)

    def party(a):
        cake(a, 750, 900, 1.35, red, 9, ('#f7b7b2', '#ffd9a8', '#f7b7b2'))
        a.coupe(300, 930, 330, red, 8, '#ffd9a8')
        a.coupe(1200, 930, 330, red, 8, '#ffd9a8')
        for x, y in ((230, 420), (330, 300), (1240, 320), (1150, 210), (480, 230), (1290, 500), (210, 560)):
            a.path(star(x, y, 30, .3, 4), red)
    d.art('Cake and glasses', party, 1.8, seed=3)
    d.words('Forty', BRUSH_SCRIPT, 430, red, 750, 970)
    d.stack(750, 1530, (
        ('and not sorry about it', EDIT_IT, 92, red, 0, 34),
        ('CAKE AND DANCING AT CRISTINA’S', SANS, 38, red, .18, 8),
        ('SATURDAY 20 MARCH, FROM EIGHT', SANS, 38, red, .18, 34),
        ('No presents. Wine is not a present.', EDIT_IT, 60, red, 0, 0)), maxw=1180)
    d.save('card', 'forty', 300)


def kids_party():
    d = Page(CARD, '#8fd3f4')
    ink = '#2c3e63'

    def sky(a):
        for x, y, s in ((240, 640, 170), (1240, 560, 190), (1400, 1760, 130), (90, 1730, 130)):
            cloud(a, x, y, s, '#ffffff')
        for x, y, s, c in ((430, 330, 170, '#ff6b6b'), (1070, 300, 165, '#ffd93d'), (750, 230, 185, '#6bcb77'), (240, 420, 120, '#b088f9'), (1270, 440, 125, '#ff9f5a')):
            balloon(a, x, y, s, c)
        a.shape([(-60, 1880), (300, 1760), (760, 1850), (1200, 1740), (1560, 1830), (1560, 2160), (-60, 2160)], '#6bcb77')
        for i in range(9):
            x = 90 + i * 165
            a.path(flower_shape(x, 1960 + 40 * (i % 2), 6, 44, .26), ('#ffffff', '#ffd93d', '#ff9eb5')[i % 3])
            a.dot(x, 1960 + 40 * (i % 2), 13, '#ff9f5a' if i % 3 else '#ffd93d')
    d.art('Balloons', sky, 1.5, seed=2)
    d.words('Luca\nis five!', PUFF, 270, '#ffffff', 750, 790, spacing=-.22)
    d.rect(180, 1390, 1140, 330, '#ffffff', 'Card', 90)
    d.words('Saturday 17 April, 3 - 6 pm', PUFF, 70, ink, 750, 1430, maxw=1040)
    d.words('12 Main Street, in the garden', GROT_TEXT, 54, ink, 750, 1530, maxw=1040)
    d.words('Bring boots, there will be mud.', GROT_TEXT, 54, ink, 750, 1600, maxw=1040)
    d.save('card', 'kids-party', 300)


def for_mum():
    d = Page(CARD, '#e8574a')
    cream = '#fff1dc'

    def bouquet(a):
        green = '#2f5d50'
        for x, y in ((330, 1130), (1170, 1120), (540, 900), (960, 890), (210, 1420), (1290, 1430), (750, 820)):
            a.sprig([(750, 2140), ((x + 750) / 2, (y + 2140) / 2 + 40), (x, y)], green, 130, 13, thick=9)
        spots = ((430, 1280, 'ran', '#ffc2a1'), (750, 1130, 'rose', '#ffd9cf'), (1080, 1280, 'anemone', cream), (570, 1520, 'anemone', '#ffb84d'), (930, 1540, 'ran', '#f7a6b8'),
                 (270, 1620, 'daisy', None), (1240, 1620, 'daisy', None), (750, 1760, 'rose', '#ffb199'), (440, 1850, 'cosmos', '#fbd0dc'), (1080, 1850, 'cosmos', '#fbd0dc'))
        for x, y, kind, c in spots:
            if kind == 'rose': a.rose(x, y, 200, c)
            elif kind == 'ran': a.ranunculus(x, y, 165, c)
            elif kind == 'anemone': a.anemone(x, y, 172, c, '#3a2b3d')
            elif kind == 'cosmos': a.cosmos(x, y, 165, c)
            else: a.daisy(x, y, 130)
    d.art('Flowers', bouquet, 2.4, seed=17)
    d.words('Mum,', SOFT, 420, cream, 750, 60, letters=-.03)
    d.words('you were right.', SOFT_IT, 170, cream, 750, 520)
    d.save('card', 'for-mum', 300)


def voucher():
    d = Page((1800, 850), '#23463c')
    gold, cream = '#e2bd78', '#f8f0df'
    d.frame(notched(50, 50, 1700, 750, 60), gold, 5, 'Frame')

    def branch(a):
        a.olive([(60, 800), (240, 560), (470, 110)], '#8fae93', '#c98a5a', 120, 13, 7)
        a.eucalyptus([(150, 830), (420, 640), (620, 330)], '#a9c0ac', 96, 9, '#7f9a80', 7)
        a.rose(210, 640, 130, '#e9b7a2')
        a.anemone(400, 700, 105, cream, '#2b2f3a', gold)
        a.ranunculus(110, 470, 90, '#d98a72')
    d.art('Flowers', branch, 1.8, seed=9)
    d.words('GIFT VOUCHER', GARAMOND, 46, gold, 1180, 150, letters=.34)
    d.words('A quiet hour', COPPER, 210, cream, 1180, 195, maxw=1040)
    d.words('for', GARAMOND_IT, 54, gold, 760, 505, 'left')
    d.rect(850, 560, 380, 3, gold, 'Line')
    d.words('worth', GARAMOND_IT, 54, gold, 1270, 505, 'left')
    d.rect(1420, 560, 230, 3, gold, 'Line')
    d.words('YOUR STUDIO · 12 MAIN STREET · 0700 000 000', GARAMOND, 32, cream, 1205, 655, letters=.18, maxw=900)
    d.save('business', 'gift-voucher', 300)


def order_thanks():
    d = Page((1240, 1748), '#ffd9c7')
    ink = '#d1432f'
    d.art('Waves', lambda a: [a.path(smooth([(x, 1230 + i * 74 + 26 * math.sin(x / 78 + i)) for x in range(-60, 1330, 39)]), 'none', ink, 13) for i in range(8)], 0)
    d.art('Badge', lambda a: a.path(flower_shape(990, 1130, 12, 200, .1), ink), 0)
    d.words('packed\nby hand', PUFF, 62, '#ffd9c7', 990, 1050, spacing=-.1, turn=-10)
    d.words('It’s\nyours\nnow.', SOFT, 310, ink, 80, 50, 'left', spacing=-.36, letters=-.03)
    d.words('Thank you for buying from a small shop.\nTell us how it fits: @yourshop', GROT_TEXT, 44, ink, 88, 1040, 'left', maxw=640)
    d.save('business', 'thanks-for-your-order', 300)


def restaurant():
    d = Page((1754, 2480), '#fbf5e9')
    ink, red = '#2a2622', '#b8402e'
    d.art('Stripes', lambda a: [a.path('M%d 0h73v150a36.5 36.5 0 0 1 -73 0Z' % (i * 73), red if i % 2 == 0 else '#fffdf8') for i in range(25)], 0)
    d.words('Trattoria Rosa', SOFT_IT, 220, red, 877, 220, letters=-.02)
    d.words('OPEN EVERY EVENING BUT MONDAY', SANS, 36, ink, 877, 500, letters=.3)
    columns = ((130, (('To share', (('Focaccia, rosemary, salt', '5'), ('Olives and warm almonds', '6'), ('Burrata, peaches, basil', '12'), ('Fried squash flowers', '10'))),
                      ('Pasta', (('Tomato, a lot of butter', '12'), ('Clams, chili, parsley', '17'), ('Slow beef ragù', '16'))))),
               (927, (('From the fire', (('Half a chicken, lemon', '19'), ('Whole sea bream', '24'), ('Aubergine, honey, mint', '15'), ('Steak for two', '46'))),
                      ('Sweet', (('Tiramisu from the tray', '8'), ('Lemon tart', '8'), ('Cheese and quince', '11'))))))
    for x, parts in columns:
        y = 660
        for title, dishes in parts:
            d.words(title, SOFT, 84, red, x, y, 'left', letters=-.01)
            y += 150
            for dish, price in dishes:
                d.words(dish, EDIT, 58, ink, x, y, 'left', maxw=600)
                d.words(price, EDIT, 58, red, x + 697, y, 'right')
                y += 92
            y += 70

    def lemons(a):
        for x, y, s, turn in ((760, 2190, 210, 30), (980, 2210, 220, -24)):
            for b in (turn + 160, turn + 215):
                a.leaf(*polar(x, y, turn + 180, s * .4), b, 150, '#5f8a4e', .4)
            a.lemon(x, y, s, '#f4c83c', turn)
        a.lemon(870, 2262, 150, '#f4c83c', 0, True)
    d.art('Lemons', lemons, 2.0, seed=4)
    d.words('Tell us about allergies, we will cook around them.', EDIT_IT, 50, ink, 877, 2370)
    d.save('business', 'restaurant-menu', 212)


for _name, _make in (
        ('good-bread', bakery), ('new-in', new_in), ('spring-sale', spring_sale), ('ink-quote', ink_quote), ('five-tips', tips),
        ('happy-customer', testimonial), ('lemonade', lemonade), ('come-work-here', hiring), ('big-thank-you', big_thanks),
        ('first-coffee', coffee_story), ('this-or-that', this_or_that), ('only-24-hours', flash_story),
        ('jazz-night', jazz), ('saturday-market', market), ('flower-workshop', flower_workshop),
        ('films-under-the-stars', cinema), ('yoga-in-the-park', yoga), ('paper-exhibition', exhibition), ('summer-all-day', festival),
        ('baby-shower', baby), ('christening', christening), ('forty', birthday_adult), ('kids-party', kids_party), ('for-mum', for_mum),
        ('gift-voucher', voucher), ('thanks-for-your-order', order_thanks), ('restaurant-menu', restaurant)):
    if only(_name):
        _make()
        print('drawn', _name)
