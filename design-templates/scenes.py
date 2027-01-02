# Draws pictures for the photo frames of the design templates, so that a template looks finished before
# somebody puts a photo of their own there.
"""exports: SCENES, draw_scene(name, width, height, seed)
used_by: more-page.py
related: things.py, botanica.py
rules:   the most important thing is in the middle, because frames have all kinds of shapes. Flat colors only.
         People are nobody in particular.
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | more templates | created
"""

from botanica import Art, dark, light, mix, polar, smooth
from things import (air_balloon, box, box_path, clipped, cloud, disc, fir, glow, gradient, hills, house, peaks, poly, stroke, sunrays)


def _portrait(a, back, skin, hair, shirt, style=0, extra=None):
    """Head and shoulders, for a frame of any shape."""
    w, h = a.w, a.h
    s = min(w, h) * (.5 if w > h else .46)
    x, y = w / 2, h * .47
    box(a, 0, 0, w, h, back)
    disc(a, x + s * .1, y + s * .1, s * 1.02, light(back, .22))
    foot = h + 10
    deep = dark(skin, .16)
    if style in (0, 2):     # long hair, behind the shoulders
        a.shape([(x - s * .5, y - s * .3), (x - s * .3, y - s * .72), (x + s * .05, y - s * .82), (x + s * .4, y - s * .68), (x + s * .54, y - s * .26),
                 (x + s * .56, y + s * .3), (x + s * .68, y + s * .78), (x + s * .3, y + s * .98), (x - s * .3, y + s * .98), (x - s * .66, y + s * .78), (x - s * .56, y + s * .3)], hair)
    a.shape([(x - s * .98, foot + s * .3), (x - s * .92, y + s * 1.02), (x - s * .6, y + s * .82), (x - s * .2, y + s * .7), (x + s * .2, y + s * .7), (x + s * .6, y + s * .82),
             (x + s * .92, y + s * 1.02), (x + s * .98, foot + s * .3)], shirt)
    a.path('M%.1f %.1fV%.1fQ%.1f %.1f %.1f %.1fV%.1fZ' % (x - s * .17, y + s * .3, y + s * .7, x, y + s * .96, x + s * .17, y + s * .7, y + s * .3), skin)
    a.shape([(x - s * .17, y + s * .42), (x, y + s * .5), (x + s * .17, y + s * .42), (x + s * .16, y + s * .56), (x, y + s * .62), (x - s * .16, y + s * .56)], deep)
    for side in (-1, 1):
        disc(a, x + side * s * .41, y - s * .02, s * .08, skin, ry=s * .11)
    a.shape([(x - s * .4, y - s * .3), (x, y - s * .52), (x + s * .4, y - s * .3), (x + s * .4, y + s * .06), (x + s * .26, y + s * .38), (x, y + s * .5), (x - s * .26, y + s * .38), (x - s * .4, y + s * .06)], skin)
    # hair on top
    if style == 0:
        a.shape([(x - s * .46, y + s * .1), (x - s * .5, y - s * .36), (x - s * .2, y - s * .7), (x + s * .22, y - s * .72), (x + s * .5, y - s * .36), (x + s * .46, y + s * .1),
                 (x + s * .36, y - s * .18), (x + s * .1, y - s * .4), (x - s * .1, y - s * .26), (x - s * .36, y - s * .14)], hair)
    elif style == 1:        # short, to one side
        a.shape([(x - s * .44, y - s * .1), (x - s * .5, y - s * .44), (x - s * .24, y - s * .76), (x + s * .24, y - s * .8), (x + s * .52, y - s * .5), (x + s * .44, y - s * .1),
                 (x + s * .36, y - s * .28), (x + s * .06, y - s * .34), (x - s * .22, y - s * .42), (x - s * .36, y - s * .26)], hair)
        a.shape([(x - s * .4, y + s * .04), (x - s * .3, y + s * .3), (x, y + s * .34), (x + s * .3, y + s * .3), (x + s * .4, y + s * .04), (x + s * .32, y + s * .4), (x, y + s * .54), (x - s * .32, y + s * .4)], hair, opacity=.9)
    elif style == 2:        # a fringe
        a.shape([(x - s * .46, y + s * .2), (x - s * .5, y - s * .34), (x - s * .22, y - s * .68), (x + s * .22, y - s * .68), (x + s * .5, y - s * .34), (x + s * .46, y + s * .2), (x + s * .36, y - s * .12),
                 (x + s * .2, y - s * .16), (x, y - s * .12), (x - s * .2, y - s * .16), (x - s * .36, y - s * .12)], hair)
    elif style == 3:        # curls
        for i in range(15):
            p = polar(x, y - s * .22, 150 + i * 240 / 14, s * .47)
            disc(a, *p, s * .19, hair)
        for i in range(6):
            disc(a, x - s * .3 + i * s * .12, y - s * .5, s * .16, hair)
    ink = dark(hair, .5)
    for side in (-1, 1):
        a.path('M%.1f %.1fq%.1f -%.1f %.1f 0' % (x + side * s * .18 - s * .08, y - s * .13, s * .08, s * .05, s * .16), 'none', ink, s * .025)
        disc(a, x + side * s * .18, y, s * .033, ink, ry=s * .042)
        disc(a, x + side * s * .26, y + s * .14, s * .07, '#e8836f', opacity=.35)
    stroke(a, [(x, y + s * .02), (x - s * .035, y + s * .13), (x + s * .01, y + s * .15)], deep, s * .022)
    a.path('M%.1f %.1fQ%.1f %.1f %.1f %.1fQ%.1f %.1f %.1f %.1fZ' % (x - s * .13, y + s * .24, x, y + s * .3, x + s * .13, y + s * .24, x, y + s * .42, x - s * .13, y + s * .24), '#ffffff', '#b4483f', s * .016)
    if extra == 'headphones':
        a.path('M%.1f %.1fA%.1f %.1f 0 0 1 %.1f %.1f' % (x - s * .5, y - s * .02, s * .5, s * .7, x + s * .5, y - s * .02), 'none', '#20222c', s * .09)
        for side in (-1, 1):
            box(a, x + side * s * .5 - s * .1, y - s * .18, s * .2, s * .36, '#e8433f', s * .09)
        a.path('M%.1f %.1fQ%.1f %.1f %.1f %.1f' % (x - s * .5, y + s * .16, x - s * .46, y + s * .4, x - s * .2, y + s * .39), 'none', '#20222c', s * .035)
        disc(a, x - s * .18, y + s * .39, s * .045, '#20222c')
    elif extra == 'glasses':
        for side in (-1, 1):
            box(a, x + side * s * .19 - s * .13, y - s * .09, s * .26, s * .2, 'none', s * .07, '#20222c', s * .028)
        stroke(a, [(x - s * .06, y - s * .01), (x + s * .06, y - s * .01)], '#20222c', s * .028)


def _mountains(a):
    w, h = a.w, a.h
    box(a, 0, 0, w, h, gradient(a, ['#f7b58c', '#fbd9b0', '#fff1d8']))
    disc(a, w * .66, h * .3, min(w, h) * .11, '#fff6e0')
    peaks(a, [(w * .22, h * .3, w * .34), (w * .86, h * .27, w * .36)], h * .72, '#9aa7c7', '#ffffff', '#7f8db3')
    peaks(a, [(w * .52, h * .22, w * .36)], h * .74, '#6d7da8', '#ffffff', '#53628c')
    hills(a, h * .68, h * .03, '#5f8577', 4)
    box(a, 0, h * .74, w, h * .27, '#8fb9c4')
    for i in range(7):
        box(a, w * a.r.random() * .8, h * a.r.uniform(.77, .97), w * a.r.uniform(.1, .26), max(2, h * .006), '#d9ecef', 3)
    for i in range(9):
        side = i % 2
        fir(a, w * (a.r.uniform(-.02, .2) if side else a.r.uniform(.8, 1.02)), h * a.r.uniform(.79, 1.0), h * a.r.uniform(.2, .34), mix('#24483d', '#36685a', a.r.random()))


def _sea(a):
    w, h = a.w, a.h
    box(a, 0, 0, w, h, gradient(a, ['#58b7d6', '#a9dfe6', '#fdf3d8']))
    cloud(a, w * .24, h * .16, w * .13, '#ffffff')
    cloud(a, w * .8, h * .24, w * .1, '#ffffff')
    box(a, 0, h * .42, w, h * .4, '#1f8fa8')
    box(a, 0, h * .54, w, h * .25, '#35a9b9')
    a.path(smooth([(-40, h * .66), (w * .3, h * .7), (w * .6, h * .64), (w + 40, h * .72)]) + 'V%.1fH-40Z' % (h + 20), '#ffffff')
    a.path(smooth([(-40, h * .69), (w * .3, h * .73), (w * .6, h * .67), (w + 40, h * .75)]) + 'V%.1fH-40Z' % (h + 20), '#f6dfb4')
    s = min(w, h) * .3
    x, y = w * .5, h * .66
    stroke(a, [(x, y - s * .9), (x + s * .1, y + s * .42)], '#8a6a4c', s * .045)
    for i in range(6):
        t0, t1 = -1 + i / 3, -1 + (i + 1) / 3
        a.path('M%.1f %.1fQ%.1f %.1f %.1f %.1fQ%.1f %.1f %.1f %.1fQ%.1f %.1f %.1f %.1fZ' % (
            x, y - s * .98, x + t0 * s * .8, y - s * .85, x + t0 * s, y - s * .3, x + (t0 + t1) / 2 * s, y - s * .42, x + t1 * s, y - s * .3, x + t1 * s * .8, y - s * .85, x, y - s * .98),
            '#e8503a' if i % 2 == 0 else '#fff8ea')
    box(a, x - s * .9, y + s * .4, s * .8, s * .12, '#e8b23c', 6)
    a.path('M%.1f %.1fl%.1f -%.1f' % (x - s * .82, y + s * .44, s * .34, s * .4), 'none', '#e8b23c', s * .09)


def _room(a):
    w, h = a.w, a.h
    box(a, 0, 0, w, h, '#e9dccb')
    s = min(w, h)
    box(a, 0, h * .8, w, h * .21, '#b98d66')
    box(a, 0, h * .785, w, h * .02, '#f5ece0')
    x = w * .5
    box(a, x - s * .16, h * .12, s * .32, s * .4, '#ffffff', 4)
    box(a, x - s * .135, h * .12 + s * .025, s * .27, s * .35, '#d9745a')
    disc(a, x, h * .12 + s * .16, s * .075, '#f7e3c0')
    clipped(a, box_path(x - s * .135, h * .12 + s * .025, s * .27, s * .35), lambda: disc(a, x, h * .12 + s * .4, s * .16, '#2f4b4a'))
    y = h * .82
    box(a, x - s * .42, y - s * .3, s * .84, s * .22, '#4f7269', s * .05)
    box(a, x - s * .42, y - s * .16, s * .84, s * .13, '#5f867c', s * .03)
    for side in (-1, 1):
        box(a, x + side * s * .42 - s * .055, y - s * .2, s * .11, s * .18, '#44645c', s * .04)
        box(a, x + side * s * .36 - s * .012, y - s * .03, s * .024, s * .07, '#6b4a35')
    box(a, x - s * .3, y - s * .27, s * .17, s * .15, '#f0c46a', s * .03, turn=-8)
    box(a, x + s * .13, y - s * .27, s * .17, s * .15, '#e9dccb', s * .03, turn=7)
    px = x + s * .62
    for t in (-150, -125, -100, -80, -55, -30):
        a.leaf(px, y - s * .12, t, s * .42, '#4c7a55', .3, .16)
    poly(a, [(px - s * .1, y - s * .16), (px + s * .1, y - s * .16), (px + s * .075, y + s * .04), (px - s * .075, y + s * .04)], '#d9745a')
    lx = x - s * .64
    stroke(a, [(lx, y + s * .02), (lx, y - s * .56)], '#3a3230', s * .016)
    poly(a, [(lx - s * .07, y - s * .7), (lx + s * .07, y - s * .7), (lx + s * .12, y - s * .52), (lx - s * .12, y - s * .52)], '#fff3d6')


def _dish(a):
    w, h = a.w, a.h
    s = min(w, h) * .43
    x, y = w / 2, h / 2
    box(a, 0, 0, w, h, '#2f4b4a')
    for i in range(5):
        box(a, i * w / 5, 0, w / 10, h, '#35544f')
    disc(a, x + s * .04, y + s * .07, s, '#1a2a29', opacity=.5)
    disc(a, x, y, s, '#f6efe2')
    disc(a, x, y, s * .84, '#e3d8c4')
    disc(a, x, y, s * .8, '#d98a3a')
    for i in range(26):
        r = a.r.uniform(.2, .68) * s
        t = a.r.uniform(0, 360)
        stroke(a, [polar(x, y, t + k * 26, r + a.r.uniform(-.05, .05) * s) for k in range(5)], a.r.choice(('#ffe3a3', '#f7cf7c', '#ffd98a')), s * .055)
    for t, r in ((20, .46), (140, .5), (255, .42)):
        p = polar(x, y, t, r * s)
        disc(a, *p, s * .17, '#d8402f')
        disc(a, *p, s * .13, '#f0705a')
        for k in range(5):
            disc(a, *polar(*p, k * 72, s * .07), s * .022, '#ffe0b0')
    p = polar(x, y, 80, s * .4)
    a.shape([polar(*p, k * 60, s * a.r.uniform(.2, .26)) for k in range(6)], '#ffffff')
    disc(a, *p, s * .105, '#ffb52e')
    for i in range(9):
        q = polar(x, y, a.r.uniform(0, 360), a.r.uniform(.1, .66) * s)
        a.leaf(*q, a.r.uniform(0, 360), s * .19, '#5f9a48', .5)
    for k in (0, 1):
        stroke(a, [(x + s * (.86 + k * .13), y - s * 1.15), (x + s * (.98 + k * .1), y + s * 1.1)], '#c98a52', s * .05)


def _villa(a):
    w, h = a.w, a.h
    box(a, 0, 0, w, h, gradient(a, ['#6d8fc4', '#f3b99a', '#ffe2b8']))
    s = min(w, h)
    x, y = w * .5, h * .78
    hills(a, h * .68, h * .03, '#7f8fae', 4)
    for q in (-.62, .66):
        for t in range(3):
            fir(a, x + (q + t * .1) * s, y + s * .02, s * (.42 - t * .06), '#2f5a4c')
    box(a, x - s * .46, y - s * .27, s * .62, s * .27, '#f4efe6')
    box(a, x - s * .2, y - s * .5, s * .66, s * .24, '#ffffff')
    box(a, x - s * .24, y - s * .53, s * .74, s * .04, '#3a3f4a')
    box(a, x - s * .5, y - s * .3, s * .7, s * .035, '#3a3f4a')
    box(a, x + s * .16, y - s * .26, s * .26, s * .26, '#a8744c')
    for i in range(6):
        box(a, x + s * (.165 + i * .043), y - s * .26, s * .006, s * .26, '#8a5c3a')
    for q in (-.14, .06, .26):
        box(a, x + q * s, y - s * .46, s * .15, s * .17, '#ffd98a')
        box(a, x + (q + .07) * s, y - s * .46, s * .01, s * .17, '#3a3f4a')
    box(a, x - s * .4, y - s * .23, s * .4, s * .23, '#ffe3a3')
    for q in (-.27, -.14):
        box(a, x + q * s, y - s * .23, s * .01, s * .23, '#3a3f4a')
    box(a, x + s * .25, y - s * .17, s * .09, s * .17, '#2f3440')
    box(a, 0, y, w, h - y + 5, '#6fa06a')
    poly(a, [(x - s * .5, y + s * .05), (x + s * .1, y + s * .05), (x + s * .2, y + s * .2), (x - s * .62, y + s * .2)], '#58b7d6')
    poly(a, [(x + s * .24, y), (x + s * .36, y), (x + s * .5, h + 5), (x + s * .24, h + 5)], '#e6dccb')
    for q in (-.5, -.44, .47, .53):
        disc(a, x + q * s, y - s * .02, s * .055, '#4d8a57')


def _night_city(a):
    w, h = a.w, a.h
    box(a, 0, 0, w, h, gradient(a, ['#1a1040', '#5a2a7a', '#e0567f']))
    disc(a, w * .5, h * .46, min(w, h) * .2, '#ffd98a')
    for layer, (tone, base, lit) in enumerate((('#4a2468', .3, None), ('#22143f', .16, '#ffc65a'))):
        x = -10
        while x < w:
            bw, bh = w * a.r.uniform(.07, .14), h * a.r.uniform(base, base + .3)
            box(a, x, h - bh, bw, bh + 5, tone)
            if lit:
                n = max(2, int(bw / (w * .025)))
                for i in range(n):
                    for j in range(int(bh / (h * .05)) - 1):
                        if a.r.random() < .5:
                            box(a, x + (i + .3) * bw / n, h - bh + (j + .6) * h * .05, bw / n * .42, h * .022, lit)
            x += bw + 1


def _castle(a):
    """As from an adventure game."""
    w, h = a.w, a.h
    box(a, 0, 0, w, h, gradient(a, ['#1b2a5c', '#5d4b9a', '#f08a8a', '#ffd9a0']))
    s = min(w, h)
    disc(a, w * .5, h * .5, s * .26, '#fff0c9')
    peaks(a, [(w * .12, h * .4, w * .25), (w * .9, h * .36, w * .28)], h * .84, '#5a4f8f', None, '#4a417a')
    x, y = w * .5, h * .72
    tone = '#2a2350'
    a.shape([(x - s * .5, h + 9), (x - s * .3, y + s * .06), (x, y - s * .02), (x + s * .3, y + s * .06), (x + s * .5, h + 9)], tone)
    for q, bw, bh in ((-.2, .1, .34), (.2, .1, .3), (0, .15, .5), (-.09, .1, .2), (.1, .1, .2)):
        box(a, x + (q - bw / 2) * s, y - bh * s, bw * s, bh * s + s * .06, tone)
        poly(a, [(x + (q - bw * .66) * s, y - bh * s), (x + q * s, y - (bh + bw * 1.5) * s), (x + (q + bw * .66) * s, y - bh * s)], '#c8443f')
        box(a, x + (q - .014) * s, y - (bh - .06) * s, s * .028, s * .05, '#ffd23f', s * .014)
    hills(a, h * .84, h * .05, '#1f3a4a', 4)
    hills(a, h * .93, h * .04, '#12222e', 5, phase=2)
    # somebody with a cape
    fx, fy, k = w * .27, h * .8, s * .16
    a.shape([(fx, fy - k), (fx + k * .3, fy - k * .3), (fx + k * .2, fy + k * .5), (fx - k * .2, fy + k * .5), (fx - k * .75, fy + k * .3), (fx - k * .3, fy - k * .4)], '#c8443f')
    disc(a, fx + k * .06, fy - k * 1.05, k * .22, '#12121c')
    stroke(a, [(fx + k * .2, fy - k * .3), (fx + k * .8, fy - k * 1.2)], '#e8ecff', k * .08)


def _meadow(a):
    w, h = a.w, a.h
    box(a, 0, 0, w, h, gradient(a, ['#bfe3ef', '#fff7e0']))
    air_balloon(a, w * .5, h * .3, min(w, h) * .13, ['#e8503a', '#ffd98a', '#2f6f73'])
    air_balloon(a, w * .82, h * .22, min(w, h) * .06, ['#5b4bd6', '#ffd23f'])
    hills(a, h * .66, h * .06, '#a9c77d', 4)
    hills(a, h * .76, h * .05, '#86b060', 4, phase=2)
    hills(a, h * .88, h * .04, '#5f8f4a', 5, phase=4)
    for i in range(26):
        x, y = w * a.r.random(), h * a.r.uniform(.82, .99)
        a.line([(x, y + h * .05), (x, y)], 4, 3, '#4d7a3c')
        disc(a, x, y, min(w, h) * .018, a.r.choice(('#e8503a', '#ffd23f', '#ffffff', '#8f7bd9')))


SCENES = {
    'mountains': _mountains, 'sea': _sea, 'room': _room, 'dish': _dish, 'villa': _villa, 'city': _night_city, 'castle': _castle, 'meadow': _meadow,
    'ana': lambda a: _portrait(a, '#f0a58a', '#f1c6a5', '#5a2f24', '#2f6f73', 0),
    'tom': lambda a: _portrait(a, '#8fb9c4', '#e2ab84', '#3a2a26', '#f0c04a', 1),
    'mia': lambda a: _portrait(a, '#e9c46a', '#c98a62', '#2b1d1f', '#d8484a', 2),
    'leo': lambda a: _portrait(a, '#a9c3a0', '#8a5a40', '#1f1717', '#fff3df', 3, 'glasses'),
    'eva': lambda a: _portrait(a, '#a9bfd8', '#f4d0b5', '#d8a24a', '#7a4a8c', 2, 'glasses'),
    'gamer': lambda a: _portrait(a, '#3d2f8f', '#f1c6a5', '#8a3f2a', '#1f2238', 1, 'headphones'),
}


def draw_scene(name, width, height, seed=1):
    a = Art(width, height, seed, 0)
    SCENES[name](a)
    return a
