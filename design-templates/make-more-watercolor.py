# Cards, invitations, signs and bookmarks with painted pictures. make-more-templates.py reads this file, it does not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: paint-pictures.py paints what is placed here, into the folder PHOTOS/paint
rules:   the words are Romanian, as in the cards they were made after. Names, places and telephone numbers are invented
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | templates of the user's wife | created
"""

import calendar as _calendar

PHOTO = 'paint/photo-of-a-teddy'

KAUSHAN, CAVEAT, CAVEAT_BRUSH, MONT = 'Kaushan Script Regular', 'Caveat Medium', 'Caveat Brush Regular', 'Montserrat Medium'
PHONE_TALL = (1080, 2340)
BIG_SIGN = (2400, 1700)


def puffy(x, y, w, h):
    """The outline of a cloud, for a photo"""
    out = []
    for u, v, r, d0, d1 in ((.2, .66, .2, 90, 262), (.4, .36, .25, 180, 318), (.68, .42, .22, 226, 356), (.82, .68, .18, 276, 450)):
        out += [(x + u * w + r * w * math.cos(math.radians(k)), y + v * h + r * w * math.sin(math.radians(k)) * .96) for k in range(d0, d1 + 1, 6)]
    return out


def paint(d, name, x, y, w, v='top', name_=None, flip=False, turn=0, lock=False, opacity=None):
    """x is the middle. v: what y is, top, middle or foot"""
    loaded = d._open('paint/' + name)
    tall = w * loaded.get_height() / loaded.get_width()
    loaded.delete()
    top = y - {'top': 0, 'middle': tall / 2, 'foot': tall}[v]
    layer = d.place('paint/' + name, x - w / 2, top, w, flip=flip, turn=turn)
    layer.set_name(name_ or name.replace('-', ' ').capitalize())
    if opacity:
        layer.set_opacity(opacity)
    if lock:
        layer.set_lock_position(True)
    return top, top + tall


def spread(d, name, opacity=100):
    """A wash or a scene over the whole page"""
    loaded = d._photo('paint/' + name, d.w, d.h)
    layer = Gimp.Layer.new_from_drawable(loaded.get_layers()[0], d.image)
    loaded.delete()
    d.image.insert_layer(layer, None, 0)
    layer.set_name('Painted background')
    layer.set_opacity(opacity)
    layer.set_lock_position(True)
    d.outside().append(layer)


def heart_line(d, y, color, rays_=False, wide=70, kind='lines', x=None):
    x = d.w / 2 if x is None else x
    def draw(a):
        a.path(heart_path(x, y, 25), 'none', color, 5)
        if rays_:
            for s in (-1, 1):
                for v, u in ((-22, 44), (0, 50), (20, 42)):
                    stroke(a, [(x + s * u, y + v * .8), (x + s * (u + 24), y + v * 1.5)], color, 5)
        elif kind == 'lines':
            for s in (-1, 1):
                stroke(a, [(x + s * 40, y + 2), (x + s * (40 + wide), y + 4)], color, 4)
        elif kind == 'curls':
            for s in (-1, 1):
                stroke(a, [(x + s * 42, y + 4), (x + s * 110, y - 8), (x + s * 180, y + 10), (x + s * 214, y - 6), (x + s * 196, y - 24), (x + s * 182, y - 8)], color, 4)
    d.art('Heart', draw, 1.0, seed=3)


# ---- bookmarks for teachers, for the family and for friends ----

def thank_you_mark(name, back, wash, accent, ink, small, large, words, thanks, things, rule='lines', rays_=True, first=None, dash=False, size=134):
    d = Board(MARK, back)
    w, h = MARK
    spread(d, 'wash-' + wash)
    d.art('Edge', lambda a: a.path(box_path(13, 13, w - 26, h - 26, 46), 'none', accent, 4, dash='16 13' if dash else None), 0)
    y = 120
    if first:
        first(d)
        y = 400
    elif rays_:
        heart_line(d, 130, accent, True)
        y = 196
    d.ink(small, CAVEAT_BRUSH, 74, ink, w / 2, y + 34, maxw=450, letters=.03)
    y = d.last[3]
    d.ink(large, KAUSHAN, size, ink, w / 2, y + 30, maxw=516)
    y = d.last[3] + 58
    heart_line(d, y, accent, kind=rule)
    d.ink(words, CAVEAT_BRUSH, 64, ink, w / 2, y + 60, spacing=.06, maxw=500)
    y = d.last[3]
    if thanks:
        d.ink(thanks, KAUSHAN, 64, ink, w / 2, y + 46, maxw=470, spacing=-.05)
        y = d.last[3]
    heart_line(d, y + 64, accent, kind='none')
    for thing in things:
        paint(d, *thing[:4], v=thing[4] if len(thing) > 4 else 'foot', turn=thing[5] if len(thing) > 5 else 0)
    d.save('bookmark', name, 300)


@design
def best_kindergarten_teacher():
    thank_you_mark('best-kindergarten-teacher', '#fff3ef', 'rose', '#e0606c', '#3a2026', 'CEA MAI BUNĂ', 'Educatoare!', 'Mulțumim\npentru răbdare,\nzâmbet, griji\nși tot ce faceți\npentru noi!', None,
                   (('daisies-bunch', 150, 1440, 270), ('books-rose', 300, 1740, 520), ('cup-of-pencils', 400, 1500, 236)), dash=True)


@design
def for_the_teacher():
    def sun(d):
        paint(d, 'smiling-sun', 160, 60, 250)
        paint(d, 'paper-plane', 420, 190, 300)
    thank_you_mark('for-the-teacher', '#fffaea', 'yellow', '#c98a2e', '#3a2a1c', 'DOAMNEI', 'Învățătoare', 'O învățătoare bună\nia de mână,\ndeschide minți\nși atinge inimi!', 'Vă mulțumim!',
                   (('books-green', 300, 1690, 490), ('apple', 320, 1450, 170), ('pencil', 330, 1775, 380)), first=sun)


@design
def for_the_form_teacher():
    thank_you_mark('for-the-form-teacher', '#f1f8fe', 'blue', '#2f4f86', '#1f3156', 'DOAMNEI', 'Diriginte', 'Ne îndrumați,\nne motivați,\nne inspirați\nîn fiecare zi!', 'Vă mulțumim\ndin suflet!',
                   (('pencils-in-mesh', 140, 1660, 200), ('globe', 440, 1640, 262), ('open-book', 310, 1770, 510)), rule='curls', rays_=False)


@design
def best_teacher():
    thank_you_mark('best-teacher', '#f8f3fd', 'lilac', '#8a5fb8', '#33234a', 'CEA MAI BUNĂ', 'Profesoară!', 'O profesoară bună\nlasă urme\npentru o viață!', 'Vă mulțumim!',
                   (('lavender-bunch', 110, 1680, 200), ('lavender-bunch', 508, 1690, 180), ('books-purple', 300, 1750, 480), ('mug-heart', 360, 1530, 210), ('round-glasses', 180, 1560, 230)))


@design
def best_mum():
    thank_you_mark('best-mum', '#fff4ec', 'peach', '#e0705c', '#4a2620', 'CEA MAI BUNĂ', 'Mamă!', 'Casa e acolo\nunde ești tu,\niar îmbrățișarea ta\nle vindecă pe toate.', 'Te iubesc!',
                   (('jug-of-tulips', 300, 1760, 430),), size=170)


@design
def best_dad():
    thank_you_mark('best-dad', '#f1f8f9', 'teal', '#2f6f86', '#1c3a48', 'CEL MAI BUN', 'Tată!', 'Știi să repari orice,\nai răspuns la toate\nși ții umbrela\ncând plouă.', 'Mulțumesc, tati!',
                   (('books-navy', 300, 1750, 490), ('mug-moustache', 370, 1560, 236), ('round-glasses', 168, 1570, 220)), size=170)


@design
def best_husband():
    thank_you_mark('best-husband', '#f2f8fd', 'blue', '#c8505c', '#233a5c', 'CEL MAI BUN', 'Soț!', 'Cu tine și zilele\nobișnuite au gust\nde sărbătoare.', 'Te iubesc\nși azi, și mâine!',
                   (('two-mugs', 300, 1750, 490),), size=190)


@design
def best_wife():
    thank_you_mark('best-wife', '#fff3f2', 'rose', '#d0566a', '#4c2230', 'CEA MAI BUNĂ', 'Soție!', 'Ești acasă, ești\nliniște și râs,\nești cea mai frumoasă\npoveste a mea.', 'Te iubesc!',
                   (('bouquet', 300, 1770, 420),), size=170)


@design
def best_friend():
    thank_you_mark('best-friend', '#f1fbf6', 'mint', '#3f8f78', '#1f453c', 'CEA MAI BUNĂ', 'Prietenă!', 'Îmi știi toate\nsecretele și\ntot mă placi.\nCe noroc am!', 'Rămâi aproape!',
                   (('daisies-bunch', 300, 1440, 250), ('two-mugs', 300, 1760, 470)))


@design
def best_sister():
    thank_you_mark('best-sister', '#f8f3fd', 'lilac', '#b0609c', '#40244a', 'CEA MAI BUNĂ', 'Soră!', 'Prima mea prietenă,\ncomplicea mea\nla toate poznele\nși la toate visele.', 'Te iubesc!',
                   (('two-teddies', 300, 1760, 420),), size=170)


@design
def best_brother():
    thank_you_mark('best-brother', '#f1f8f9', 'teal', '#d0743a', '#1f3f50', 'CEL MAI BUN', 'Frate!', 'Ne-am certat pe\ntelecomandă, dar\npe tine te-aș alege\nde fiecare dată.', 'Mulțumesc, frate!',
                   (('books-green', 300, 1760, 480), ('football', 380, 1570, 200), ('pencil', 190, 1586, 210)), size=170)


@design
def best_grandma():
    thank_you_mark('best-grandma', '#fffaea', 'yellow', '#c8606c', '#4a3020', 'CEA MAI BUNĂ', 'Bunică!', 'Povești la gura sobei,\nplăcinte calde și\no inimă cât casa.', 'Te iubesc, buni!',
                   (('yarn', 300, 1750, 440),), size=160)


@design
def best_grandpa():
    thank_you_mark('best-grandpa', '#fbf6ec', 'sand', '#a8643c', '#40301f', 'CEL MAI BUN', 'Bunic!', 'Mâini muncite,\nsfaturi bune și\ncele mai frumoase\nîntâmplări din lume.', 'Te iubesc, bunicule!',
                   (('books-autumn', 300, 1760, 480), ('apple', 400, 1530, 150), ('round-glasses', 200, 1550, 240)), size=160)


# ---- cheerful animals ----

def animal_mark(name, scene, animal, words, font_name, color, x=300, foot=1740, wide=490, size=118, top=92, spacing=-.2, glow_=None):
    d = Board(MARK, '#ffffff')
    spread(d, 'scene-' + scene)
    paint(d, animal, x, foot, wide, 'foot')
    d.ink(words, font_name, size, color, 300, top, spacing=spacing, maxw=490, shadow=glow_)
    d.save('bookmark', name, 300)


@design
def christmas_mouse():
    animal_mark('christmas-mouse', 'christmas', 'christmas-mouse', 'Sărbători\nfericite!', VIBES, '#b81f28', x=306, wide=500, size=170, top=90)


@design
def winter_fox():
    animal_mark('winter-fox', 'winter', 'winter-fox', 'Iarnă\nca-n povești!', SURF, '#ffffff', wide=500, size=96, top=110, spacing=-.35, glow_=(0, 5, '#2f5a80', 10, .55))


@design
def spring_squirrel():
    animal_mark('spring-squirrel', 'spring', 'spring-squirrel', 'Bine ai venit,\nprimăvară!', SURF, '#b8446a', wide=490, size=88, top=96, spacing=-.35)


@design
def easter_rabbit():
    animal_mark('easter-rabbit', 'easter', 'easter-rabbit', 'Hristos\na înviat!', VIBES, '#a8202a', wide=440, size=170, top=80, foot=1750)


@design
def summer_bear():
    animal_mark('summer-bear', 'summer', 'summer-bear', 'Vară\ncu gust de mare', SURF, '#1f6f94', wide=450, size=92, top=90, spacing=-.35)


@design
def holiday_mouse():
    animal_mark('holiday-mouse', 'mountains', 'holiday-mouse', 'Vacanță\nplăcută!', SURF, '#c8502f', x=306, wide=500, size=112, top=90, spacing=-.35)


@design
def autumn_hedgehog():
    animal_mark('autumn-hedgehog', 'autumn', 'autumn-hedgehog', 'Toamnă\ncu povești', SURF, '#8f3a22', x=316, wide=500, size=112, top=90, spacing=-.35)


# ---- one saying each ----

@design
def you_can_do_it():
    d = Board(MARK, '#fdfdfb')
    w, h = MARK
    ink = '#1d2b36'
    paint(d, 'blue-splash', 190, 400, 330)
    paint(d, 'music-strings', 300, 660, 640)
    paint(d, 'treble-clef', 320, 620, 330)
    paint(d, 'piano-keys', 300, h, 620, 'foot')
    paint(d, 'music-notes', 196, 450, 124)
    paint(d, 'music-note', 470, 500, 96, turn=8)
    paint(d, 'music-note', 540, 40, 58, turn=10)
    paint(d, 'music-note', 84, 300, 54, turn=-6)
    d.ink('“You can', PLAY, 112, ink, 276, 130, maxw=400)
    d.ink('do it.”', PLAY, 112, ink, 330, 270, maxw=330)
    d.save('bookmark', 'you-can-do-it', 300)


@design
def step_by_step():
    d = Board(MARK, '#fbfdfb')
    paint(d, 'quote-mountain', 300, 1800, 600, 'foot', lock=True)
    d.ink('Pas', SURF, 190, '#1f5a52', 300, 190)
    d.ink('cu pas', SURF, 190, '#1f5a52', 300, 380, maxw=480)
    d.ink('AJUNGI ACOLO SUS', SANS, 40, '#d8603c', 300, 660, letters=.14, maxw=460)
    d.save('bookmark', 'step-by-step', 300)


@design
def be_the_light():
    d = Board(MARK, '#fbfcfd')
    paint(d, 'quote-lighthouse', 300, 1800, 600, 'foot', lock=True)
    d.ink('Fii lumina', VIBES, 180, '#1f4a6c', 300, 190, maxw=480)
    d.ink('pe care vrei\ns-o întâlnești', EDIT_IT, 92, '#1f4a6c', 300, 390, maxw=470)
    d.rule(300, 660, 120, '#d8453c', 5)
    d.save('bookmark', 'be-the-light', 300)


# ---- hearts of patterned paper ----

def heart_shape(x, y, s):
    """Tall and a little crooked, as if it was cut by hand"""
    return smooth([(x + u * s, y + v * s) for u, v in ((-.1, -.56), (-.24, -.84), (-.54, -.98), (-.84, -.84), (-.9, -.5), (-.7, -.12), (-.3, .36), (-.02, .78), (.12, 1.16))]) + \
        smooth([(x + u * s, y + v * s) for u, v in ((.12, 1.16), (.2, .74), (.5, .22), (.84, -.26), (.98, -.68), (.86, -1.02), (.54, -1.12), (.2, -.94), (-.1, -.56))]).replace('M', 'L', 1) + 'Z'


def _dots(a, x, y, s):
    box(a, x - s * 1.2, y - s * 1.3, s * 2.4, s * 2.6, '#c8323c')
    for i in range(24):
        for j in range(26):
            disc(a, x - s * 1.1 + i * s * .1 + (j % 2) * s * .05, y - s * 1.2 + j * s * .1, s * .018, '#fbe9dc')


def _rings(a, x, y, s):
    box(a, x - s * 1.2, y - s * 1.3, s * 2.4, s * 2.6, '#7f9440')
    for i in range(6):
        for j in range(7):
            u, v = x - s * 1.0 + i * s * .44 + (j % 2) * s * .22, y - s * 1.2 + j * s * .38
            for r, c in ((.21, '#e9e6bf'), (.17, '#9aae52'), (.12, '#e9e6bf'), (.08, '#5f7430')):
                disc(a, u, v, s * r, c)
    for t in (-.7, .1):
        stroke(a, [(x + t * s - s * .5, y + s * 1.2), (x + t * s + s * .9, y - s * 1.2)], '#e9e6bf', s * .09, soft=False)
        stroke(a, [(x + t * s - s * .5, y + s * 1.2), (x + t * s + s * .9, y - s * 1.2)], '#c8402f', s * .035, soft=False)


def _folk(a, x, y, s):
    box(a, x - s * 1.2, y - s * 1.3, s * 2.4, s * 2.6, '#dd5763')
    for i in range(30):
        disc(a, x - s * 1.1 + a.r.random() * s * 1.1, y - s * 1.1 + a.r.random() * s * 2.2, s * .03, 'none', '#f09aa0', 2)
    poly(a, [(x + s * .0, y - s * 1.3), (x + s * 1.2, y - s * 1.3), (x + s * 1.2, y + s * 1.3), (x - s * .2, y + s * 1.3)], '#4a3130')
    for u, v, r, c in ((.5, -.62, .34, '#e0a43a'), (.3, .02, .26, '#3f6f8f'), (.84, -.1, .24, '#d8453c'), (.14, .48, .2, '#8fa04a'), (.5, .4, .18, '#e0a43a')):
        a.path(petal_path(x + u * s, y + v * s, 8, r * s, .2), c)
        a.path(petal_path(x + u * s, y + v * s, 8, r * s * .66, .2, 22), light(c, .45))
        disc(a, x + u * s, y + v * s, r * s * .28, dark(c, .35))
        disc(a, x + u * s, y + v * s, r * s * .14, '#fbe9dc')
    for u, v, d in ((.1, -.86, 60), (.86, -.5, 20), (.06, .2, 140), (.62, .14, -30)):
        a.leaf(x + u * s, y + v * s, d, s * .26, '#8fa04a', .5)


def _leaves(a, x, y, s):
    box(a, x - s * 1.2, y - s * 1.3, s * 2.4, s * 2.6, '#1f5a7c')
    for i in range(5):
        u = x - s * 1.0 + i * s * .5
        a.sprig([(u, y + s * 1.3), (u + s * .24, y + s * .4), (u - s * .06, y - s * .4), (u + s * .2, y - s * 1.3)], '#5fb8c0', s * .26, 15, .5, 50, thick=s * .03)
        a.ranunculus(u + s * .18, y - s * .3 + (i % 2) * s * .8, s * .2, '#7accce', '#2f7f96')


def _plain(a, x, y, s):
    box(a, x - s * 1.2, y - s * 1.3, s * 2.4, s * 2.6, '#35b0b4')
    disc(a, x + s * .1, y - s * .74, s * .36, '#8ccf4a')
    disc(a, x + s * .1, y - s * .74, s * .2, '#35b0b4')
    disc(a, x + s * .1, y + s * 1.14, s * .34, '#8ccf4a')


def _tape(a, x, y, s):
    box(a, x - s * 1.2, y - s * 1.3, s * 2.4, s * 2.6, '#e9dcb8')
    for i, c in enumerate(('#d8503c', '#e9dcb8', '#8a6a4a', '#3f7f7a', '#e9dcb8', '#d8503c')):
        v = y - s * 1.3 + i * s * .44
        ink = '#33261f' if c == '#e9dcb8' else '#1f1814'
        box(a, x - s * 1.2, v, s * 2.4, s * .44, c)
        for k in range(36):
            u = x - s * 1.2 + k * s * .068
            stroke(a, [(u, v), (u, v + s * (.26 if k % 4 == 0 else .13))], ink, s * .016, soft=False)
        stroke(a, [(x - s * 1.2, v), (x + s * 1.2, v)], ink, s * .014, soft=False)


HEARTS = (('dots', _dots, 'Dotted heart'), ('rings', _rings, 'Green heart'), ('folk', _folk, 'Heart with flowers'), ('leaves', _leaves, 'Heart with leaves'), ('plain', _plain, 'Turquoise heart'), ('tape', _tape, 'Tape measure heart'))


def heart_tag(d, pattern, x, y, w, text='love you', seed=5):
    """A white label with round corners, a hole and a heart that one sees through a cut"""
    s = w * .36
    hx, hy = x + w * .49, y + w * .86
    d.art('Heart', lambda a: (clipped(a, heart_shape(hx, hy, s), lambda: pattern(a, hx, hy, s)),
                              a.path(heart_shape(hx, hy, s), 'none', '#3a2f2c', 3, .5),
                              clipped(a, heart_shape(hx, hy, s), lambda: a.path(heart_shape(hx + 5, hy + 7, s), 'none', '#1f1614', 15, .22))), 0, seed=seed)
    d.ink(text, CAVEAT, w * .19, '#2a2422', x + w * .5, y + w * 1.56, maxw=w * .7, turn=0)


def _heart_design(key, pattern):
    def made():
        d = Board((720, 1440), '#ffffff')
        d.art('Edge', lambda a: (a.path(box_path(8, 8, 704, 1424, 80), 'none', '#d9d4cc', 3), disc(a, 360, 84, 23, '#efeae2', '#c9c2b8', 3)), 0)
        heart_tag(d, pattern, 0, 76, 720)
        d.save('bookmark', 'love-heart-' + key, 300)
    made.__name__ = 'love_heart_' + key
    return made


for _key, _pattern, _ in HEARTS:
    design(_heart_design(_key, _pattern))


@design
def love_hearts_page():
    """All six on an A4 page, to print and cut"""
    d = Board((2480, 3508), '#ffffff')
    for i, (key, pattern, _) in enumerate(HEARTS):
        x, y = 130 + (i % 3) * 760, 160 + (i // 3) * 1640
        d.art('Cut', lambda a: (a.path(box_path(x, y, 700, 1480, 80), 'none', '#9a9a9a', 3, dash='16 12'), disc(a, x + 350, y + 80, 22, 'none', '#9a9a9a', 3)), 0)
        heart_tag(d, pattern, x, y + 84, 700, seed=5 + i)
    d.save('bookmark', 'love-hearts-page', 300)


# ---- flowers, and a calendar for the back ----

def gold_rule(d, y, color='#b98a3a', wide=110):
    def draw(a):
        x = d.w / 2
        for s in (-1, 1):
            stroke(a, [(x + s * 34, y), (x + s * wide, y)], color, 3)
            a.leaf(x + s * 6, y + 4, -90 + s * 52, 26, color, .44, 0, half=False)
        a.leaf(x, y + 6, -90, 30, color, .5, 0, half=False)
    d.art('Ornament', draw, 0)


@design
def peace_of_god():
    d = Board(MARK, '#fdf9f6')
    w, h = MARK
    gold, ink = '#a8792c', '#5a4a3a'
    spread(d, 'wash-lilac', 34)
    paint(d, 'peonies-top', 214, -70, 560)
    paint(d, 'peonies-foot', 300, h + 20, 590, 'foot')
    d.ink('Pacea lui', VIBES, 150, gold, w / 2, 420, maxw=440)
    d.ink('Dumnezeu,', VIBES, 168, gold, w / 2, 550, maxw=500)
    gold_rule(d, 748)
    d.ink('care covârșește\norice minte,\nsă păzească\ninimile voastre', PLAY, 42, ink, w / 2, 782, spacing=.02, maxw=470)
    d.ink('Filipeni 4, 7', SANS, 28, gold, w / 2, 1004, letters=.16)
    d.save('bookmark', 'peace-of-god', 300)


MONTHS = ('IANUARIE', 'FEBRUARIE', 'MARTIE', 'APRILIE', 'MAI', 'IUNIE', 'IULIE', 'AUGUST', 'SEPTEMBRIE', 'OCTOMBRIE', 'NOIEMBRIE', 'DECEMBRIE')
# the days off by law in Romania
DAYS_OFF = {2027: ((1, 1), (1, 2), (1, 6), (1, 7), (1, 24), (4, 30), (5, 1), (5, 2), (5, 3), (6, 1), (6, 20), (6, 21), (8, 15), (11, 30), (12, 1), (12, 25), (12, 26))}


@design
def calendar_back():
    """For the back of a bookmark. Each month is two texts: the days of work, and the red ones"""
    year = 2027
    d = Board(MARK, '#fdf9f6')
    w, h = MARK
    pink, red, ink = '#c22a78', '#cf1f2e', '#2a2226'
    paint(d, 'peonies-foot', 90, 1010, 420, 'middle', opacity=38)
    paint(d, 'peonies-top', 480, -20, 380, opacity=38)
    cell, row, left = 37, 30, 30
    def origin(m):
        return left + (m % 2) * 278, 84 + (m // 2) * 268 + (100 if m > 5 else 0)
    weeks = [_calendar.Calendar(6).monthdayscalendar(year, m + 1) for m in range(12)]
    def grids(a):
        for m in range(12):
            x, y = origin(m)
            n = len(weeks[m])
            box(a, x, y, cell * 7, row * (n + 1), '#ffffff')
            box(a, x, y, cell * 7, row, pink)
            for j, week in enumerate(weeks[m]):
                for i, day in enumerate(week):
                    if (m + 1, day) in DAYS_OFF[year]:
                        box(a, x + i * cell, y + (j + 1) * row, cell, row, '#ffe49a')
            a.path(''.join('M%d %dV%d' % (x + i * cell, y + row, y + row * (n + 1)) for i in range(8)) + ''.join('M%d %dH%d' % (x, y + row * j, x + cell * 7) for j in range(1, n + 2)), 'none', '#e3d5da', 1.5)
    d.art('Months', grids, 0)
    size = cell / 1.8
    probe = d.words('1\n1', TYPED, size, ink, 0, 0, 'left')
    one = d.words('1', TYPED, size, ink, 0, 0, 'left')
    gap = row - (probe.get_height() - one.get_height())
    rise = (row - one.get_height()) / 2
    d.image.remove_layer(probe)
    d.image.remove_layer(one)
    for m in range(12):
        x, y = origin(m)
        d.ink(MONTHS[m], MONT, 24, ink, x + cell * 3.5, y - 32)
        d.words(' D  L Ma Mi  J  V  S', TYPED, size, '#ffffff', x + 3, y + rise + 2, 'left').set_name('Days of the week')
        for color_, mine in ((ink, lambda i, day: 0 < i < 6 and (m + 1, day) not in DAYS_OFF[year]), (red, lambda i, day: i in (0, 6) or (m + 1, day) in DAYS_OFF[year])):
            rows = [' '.join('%2s' % (day if day and mine(i, day) else '') for i, day in enumerate(week)) for week in weeks[m]]
            # empty lines keep their place
            layer = d.words('\n'.join(rows), TYPED, size, color_, x + 3, y + row + rise + 2, 'left', spacing=gap / size)
            layer.set_name(MONTHS[m].capitalize())
    d.ink(str(year), PUFF, 104, pink, w / 2, 84 + 3 * 268 - 28, letters=.06)
    d.save('bookmark', 'flower-calendar', 300)


def cut_corners(d, color='#c9b9a4', size=130):
    """Where to cut the upper corners, and the hole"""
    d.art('Cut', lambda a: (poly(a, [(-2, -2), (size, -2), (-2, size * 1.5)], '#ffffff'), poly(a, [(d.w + 2, -2), (d.w - size, -2), (d.w + 2, size * 1.5)], '#ffffff'), disc(a, d.w / 2, 110, 24, '#ffffff', color, 2)), 0)


@design
def painted_tulips():
    d = Board(MARK, '#fbf7da')
    spread(d, 'paper-cream', 80)
    paint(d, 'tulips-tall', 300, 1810, 690, 'foot')
    cut_corners(d)
    d.save('bookmark', 'painted-tulips', 300)


@design
def painted_lavender():
    d = Board(MARK, '#f8f4fc')
    spread(d, 'wash-lilac', 60)
    paint(d, 'lavender-tall', 300, 1770, 560, 'foot')
    d.ink('Lavandă', VIBES, 170, '#6a4f9c', 300, 230, maxw=470)
    d.ink('O PAGINĂ DE LINIȘTE', SANS, 30, '#6a4f9c', 300, 440, letters=.14, maxw=450)
    cut_corners(d)
    d.save('bookmark', 'painted-lavender', 300)


@design
def painted_magnolia():
    d = Board(MARK, '#fdf7f2')
    spread(d, 'wash-peach', 44)
    paint(d, 'magnolia-foot', 330, 1800, 600, 'foot')
    paint(d, 'magnolia-corner', 420, 70, 840)
    d.ink('Înflorește', VIBES, 150, '#a8485c', 300, 790, maxw=480)
    d.ink('în ritmul tău', EDIT_IT, 76, '#5a4440', 300, 980, maxw=420)
    cut_corners(d)
    d.save('bookmark', 'painted-magnolia', 300)


@design
def old_poppies():
    d = Board(MARK, '#f6eedb')
    w, h = MARK
    d.frame(box_path(30, 30, w - 60, h - 60), '#a8332c', 3)
    d.place('wild-flowers-2', 50, 720, 500)
    d.place('wild-flowers-3', 20, 1190, 300)
    d.place('wild-flowers-4', 290, 1230, 290)
    d.ink('Flori\nde câmp', EDIT_IT, 170, '#a8332c', w / 2, 180, spacing=-.18, maxw=480)
    d.ink('strânse între pagini', EDIT, 54, '#3b2a22', w / 2, 560, maxw=440)
    d.save('bookmark', 'field-flowers', 300)


def photo_flower(name, photo, back, ink, accent, words, small, places):
    d = Board(MARK, back)
    for x, y, s, turn in places:
        d.place(photo, x - s / 2, y - s / 2, s, turn=turn, shadow=(0, 12, dark(back, .6), 22, .35))
    d.ink(words, EDIT_IT, 150, ink, 300, 190, spacing=-.16, maxw=490)
    d.ink(small, SANS, 32, accent, 300, d.last[3] + 50, letters=.16, maxw=460)
    cut_corners(d, dark(back, .2))
    d.save('bookmark', name, 300)


@design
def real_gerbera():
    photo_flower('real-gerbera', 'bloom-1', '#fbd7dd', '#8f1f4c', '#8f1f4c', 'Zâmbește,\ne floare!', 'PAGINA DE AZI', ((300, 1330, 760, 0), (90, 800, 300, 20), (520, 900, 250, -30)))


@design
def real_camellia():
    photo_flower('real-camellia', 'camellia-invitation-1', '#f4ece0', '#a8283c', '#5a4a3a', 'Roșu\naprins', 'AICI AM RĂMAS', ((210, 1440, 640, 0), (470, 1010, 380, 40), (120, 850, 240, -50)))


@design
def real_white_flower():
    photo_flower('real-white-flower', 'white-flower-save-the-date-1', '#2f4a3f', '#fbf6e6', '#e8c870', 'Respiră\nadânc', 'ȘI MAI CITEȘTE PUȚIN', ((250, 1400, 720, 0), (480, 940, 360, 30), (110, 890, 230, 60)))


# ---- cards ----

@design
def christening():
    d = Board(CARD, '#f7f3ea')
    blue, gold, ink = '#5f7ea8', '#a07c3c', '#4c5548'
    paint(d, 'olive-wreath', 750, 232, 880, name_='Olive wreath')
    paint(d, 'white-dove', 752, 612, 500, 'middle', name_='Dove')
    d.stack(750, 1170, (
        ('THE CHRISTENING OF', GARAMOND, 42, gold, .26, 10),
        ('Matei Ioan', COPPER, 230, blue, 0, 20),
        ('Sunday, 16 May 2027, at noon', GARAMOND_IT, 66, ink, 0, 6),
        ('Church of the Holy Trinity', GARAMOND_IT, 66, ink, 0, 44),
        ('LUNCH WITH THE FAMILY AFTER THAT', GARAMOND, 38, gold, .2, 0)), maxw=1200, until=1890)
    d.save('card', 'christening', 300)


@design
def new_home():
    d = Board(CARD, '#efeae2')
    w, h = CARD
    green, text = '#2f5646', '#3f5148'
    d.art('Lines', lambda a: (stroke(a, [(-20, 400), (110, 440), (230, 410), (290, 330)], green, 12), stroke(a, [(1080, 400), (1130, 300), (1290, 260), (1530, 330)], green, 12),
                              box(a, 350, 1698, 800, 4, green), box(a, 0, 1926, w, 4, green)), 0)
    for x, y, s in ((210, 250, 170), (110, 190, 74), (310, 320, 66), (1290, 1750, 170), (1190, 1690, 60), (1390, 1830, 56)):
        paint(d, 'gold-sparkle', x, y, s, 'middle')
    d.ink('Cu mare bucurie,\nvă anunțăm că ne-am mutat în', PLAY, 52, text, w / 2, 130, spacing=.1)
    paint(d, 'young-tree', 400, 1450, 420, 'foot')
    paint(d, 'dry-twig', 1150, 1450, 330, 'foot')
    paint(d, 'little-house', w / 2, 1440, 760, 'foot')
    for x in (350, 1150):
        paint(d, 'fence', x, 1450, 190, 'foot')
    paint(d, 'grass', w / 2, 1490, 1230, 'foot')
    d.ink('casă nouă', KAUSHAN, 220, green, w / 2, 380, maxw=1080)
    d.ink('5 iunie 2027  |  ora 17:00', PLAY, 52, text, w / 2, 1620)
    d.ink('Aleea Crinilor, nr. 4,\nBucurești', PLAY, 52, text, w / 2, 1730, spacing=.1)
    d.ink('Vă așteptăm să sărbătorim împreună!', PLAY, 46, text, w / 2, 1984)
    d.save('card', 'new-home', 300)


@design
def champagne_wishes():
    d = Board(CARD, '#f9f8f6')
    w, h = CARD
    ink = '#2f2b28'
    paint(d, 'champagne-bubbles', w / 2, 60, 440)
    paint(d, 'champagne-glass-left', 594, 1350, 420, 'foot')
    paint(d, 'champagne-glass-right', 906, 1350, 420, 'foot')
    paint(d, 'champagne-left', 420, 1480, 730, 'foot')
    paint(d, 'champagne-right', 1090, 1480, 730, 'foot')
    d.ink('FERICIRE, IUBIRE ȘI MULTE\nAMINTIRI MINUNATE!', DECO, 76, ink, w / 2, 1555, letters=.08, spacing=.34, maxw=1160)
    d.ink('CASĂ DE PIATRĂ!', DECO, 124, ink, w / 2, 1830, letters=.07, maxw=1200)
    d.save('card', 'champagne-wishes', 300)


@design
def wildflower_arch():
    d = Board(CARD, '#ffffff')
    w, h = CARD
    paint(d, 'wild-arch', w / 2, 0, w, lock=True)
    d.art('Arch', lambda a: a.path(arch(262, 250, 976, 1590), '#ffffff', None, 0, .86), 0)
    d.frame(arch(262, 250, 976, 1590), '#b99a3f', 12)
    d.ink('Scrie aici', VIBES, 190, '#a8883a', w / 2, 900)
    d.ink('un gând frumos', EDIT_IT, 84, '#6a5f4a', w / 2, 1110)
    d.save('card', 'wildflower-arch', 300)


# ---- wedding invitations ----

def church_icon(a, x, y, s, c, w=5):
    """An Orthodox one, with a round dome"""
    stroke(a, [(x - s, y + s), (x - s, y + .1 * s), (x, y - .36 * s), (x + s, y + .1 * s), (x + s, y + s), (x - s, y + s)], c, w, soft=False)
    a.path('M%.1f %.1fv%.1fq%.1f %.1f %.1f %.1fq%.1f %.1f %.1f %.1fv%.1f' % (x - .34 * s, y - .2 * s, -.42 * s, -.06 * s, -.34 * s, .34 * s, -.5 * s, .4 * s, .16 * s, .34 * s, .5 * s, .42 * s), 'none', c, w)
    stroke(a, [(x, y - 1.12 * s), (x, y - 1.66 * s)], c, w, soft=False)
    stroke(a, [(x - .17 * s, y - 1.46 * s), (x + .17 * s, y - 1.46 * s)], c, w, soft=False)
    a.path('M%.1f %.1fv%.1fa%.1f %.1f 0 0 1 %.1f 0v%.1f' % (x - .24 * s, y + s, -.5 * s, .24 * s, .24 * s, .48 * s, .5 * s), 'none', c, w)


def glasses_icon(a, x, y, s, c, w=5):
    for k in (-1, 1):
        def draw(k=k):
            a.path('M-%.1f -%.1fq%.1f %.1f %.1f %.1fq%.1f -%.1f %.1f -%.1fZ' % (.3 * s, 1.3 * s, -.02 * s, 1.2 * s, .3 * s, 1.25 * s, .32 * s, .05 * s, .3 * s, 1.25 * s), 'none', c, w)
            stroke(a, [(0, -.05 * s), (0, .9 * s)], c, w, soft=False)
            stroke(a, [(-.26 * s, .92 * s), (.26 * s, .92 * s)], c, w, soft=False)
            stroke(a, [(-.29 * s, -.8 * s), (.29 * s, -.8 * s)], c, w * .7, soft=False)
        at(a, x + k * .42 * s, y, draw, 1, -k * 12)


def wedding_invitation(name, paper, wash, corner, foot, accent, ink, one, two, day, number, month, parents, godparents, church, place, confirm, phones, corner_at=(540, -20, 1080), foot_at=(1120, 760), names=None):
    d = Board(CARD, paper)
    w, h = CARD
    spread(d, 'paper-' + wash, 62)
    paint(d, corner, *corner_at)
    paint(d, foot, foot_at[0], h + 20, foot_at[1], 'foot')
    x = names or 1040
    d.ink(one, VIBES, 205, ink, x + 30, 450, maxw=620)
    d.ink(two, VIBES, 205, ink, x - 110, 640, maxw=620)
    d.ink('&', VIBES, 250, accent, x + 300, 590)
    small = 43
    d.ink('Avem deosebita plăcere de a vă invita la celebrarea\ncăsătoriei noastre', SANS, small, ink, w / 2, 886, spacing=-.08)
    d.ink(day, VIBES, 98, ink, 470, 1122, v='foot')
    d.ink(number, VIBES, 124, accent, 690, 1122, v='foot')
    d.ink(month, VIBES, 98, ink, 1030, 1122 + (26 if 'p' in month else 0), v='foot', maxw=560)
    d.rule(690, 1150, 150, accent, 4)
    d.ink('Cu binecuvântarea părinților', SANS, small, ink, w / 2, 1184)
    d.ink(parents[0], SANS, small, ink, 440, 1246)
    d.ink(parents[1], SANS, small, ink, 1060, 1246)
    d.ink('Prieteni de suflet și părinți spirituali ne vor fi nașii\n' + godparents, SANS, small, ink, w / 2, 1316, spacing=-.08)
    d.art('Church', lambda a: church_icon(a, 440, 1518, 42, ink, 4), 0)
    d.art('Glasses', lambda a: glasses_icon(a, 1060, 1512, 42, ink, 4), 0)
    d.ink(church, SANS, small, ink, 440, 1580, spacing=-.08)
    d.ink(place, SANS, small, ink, 1020, 1580, spacing=-.08, maxw=440)
    d.ink('Vă așteptăm cu drag!', VIBES, 124, accent, 600, 1780, maxw=740)
    d.ink(confirm, SANS, 36, ink, 530, 1920, spacing=-.08)
    d.ink(phones, SANS, 36, ink, 530, 2026)
    d.save('card', name, 300)


@design
def magnolia_wedding():
    wedding_invitation('magnolia-wedding', '#fbf6ec', 'cream', 'magnolia-corner', 'magnolia-foot', '#d06a86', '#33292a', 'Andrei', 'Ioana', 'Sâmbătă', '11', 'septembrie 2027',
                       ('Petru și Lucia Dobre', 'Sorin și Mihaela Rusu'), 'Radu și Elena Marin', 'Biserica\nSf. Dumitru\nOra 15:00', 'Restaurant\nGrădina cu Magnolii\nOra 19:30',
                       'Vă rugăm să confirmați prezența\npână la data de 16 august 2027', 'Andrei: 0700 000 001      Ioana: 0700 000 002', (560, -30, 1160), (1270, 470))


@design
def spring_wedding():
    wedding_invitation('spring-wedding', '#fffaf8', 'pink', 'spring-corner', 'spring-foot', '#d87a92', '#4a3a3c', 'Matei', 'Sofia', 'Sâmbătă', '22', 'mai 2027',
                       ('Ion și Ana Popescu', 'Vasile și Maria Ionescu'), 'Dan și Carmen Stan', 'Biserica\nSf. Gheorghe\nOra 14:00', 'Restaurant\nLivada în Floare\nOra 18:00',
                       'Vă rugăm să confirmați prezența\npână la data de 1 mai 2027', 'Matei: 0700 000 001      Sofia: 0700 000 002', (520, -20, 1100), (1230, 560))


@design
def summer_wedding():
    wedding_invitation('summer-wedding', '#fffaf3', 'blush', 'summer-corner', 'summer-foot', '#8a74bc', '#40383a', 'Tudor', 'Irina', 'Sâmbătă', '17', 'iulie 2027',
                       ('Gheorghe și Elena Matei', 'Nicolae și Rodica Pop'), 'Victor și Diana Luca', 'Biserica\nSf. Ilie\nOra 15:00', 'Restaurant\nCasa din Lavandă\nOra 19:00',
                       'Vă rugăm să confirmați prezența\npână la data de 20 iunie 2027', 'Tudor: 0700 000 001      Irina: 0700 000 002', (500, -30, 1060), (1240, 530))


@design
def autumn_wedding():
    wedding_invitation('autumn-wedding', '#fdf6ec', 'rust', 'autumn-corner', 'autumn-foot', '#b0522f', '#43302a', 'Vlad', 'Teodora', 'Sâmbătă', '9', 'octombrie 2027',
                       ('Mircea și Adriana Ene', 'Paul și Simona Toma'), 'Cristian și Laura Dima', 'Biserica\nSf. Parascheva\nOra 15:00', 'Restaurant\nCrama Veche\nOra 19:00',
                       'Vă rugăm să confirmați prezența\npână la data de 12 septembrie 2027', 'Vlad: 0700 000 001      Teodora: 0700 000 002', (500, -30, 1060), (1240, 530))


@design
def winter_wedding_roses():
    wedding_invitation('winter-wedding-roses', '#f6fafc', 'ice', 'winter-corner', 'winter-foot', '#a83a48', '#2f3d48', 'Luca', 'Daria', 'Sâmbătă', '15', 'ianuarie 2028',
                       ('Florin și Gabriela Neagu', 'Marius și Oana Sava'), 'Alexandru și Ruxandra Voicu', 'Biserica\nSf. Ierarh Vasile\nOra 14:00', 'Restaurant\nCabana din Brazi\nOra 18:00',
                       'Vă rugăm să confirmați prezența\npână la data de 20 decembrie 2027', 'Luca: 0700 000 001      Daria: 0700 000 002', (430, -60, 940), (1240, 530))


@design
def boho_phone_invitation():
    d = Board(PHONE_TALL, '#fffdfa')
    w, h = PHONE_TALL
    ink = '#2a2422'
    spread(d, 'paper-beige', 46)
    d.art('Page', lambda a: a.path(smooth([(-60, 260), (200, 200), (500, 270), (820, 220), (1140, 300), (1140, 1900), (900, 2140), (500, 2080), (200, 2170), (-60, 2100)], True), '#fffdfa', None, 0, .94), 0)
    paint(d, 'boho-wreath', 540, 110, 930)
    paint(d, 'boho-foot', 830, h + 10, 600, 'foot')
    d.ink('4 | 09 | 2027', GOTHIC, 78, ink, 640, 560, letters=.06)
    d.ink('Grădina de Vară', EDIT, 42, ink, 640, 652, letters=.05)
    d.ink('Alexandra și Mihnea', VIBES, 150, ink, w / 2, 1080, maxw=880)
    d.ink('ÎMPREUNĂ CU DRAGII NOȘTRI PĂRINȚI', SANS, 29, ink, w / 2, 1262, letters=.05)
    d.ink('ANA ȘI ȘTEFAN MUREȘAN', SANS, 28, ink, 292, 1334, letters=.03, v='middle')
    d.ink('&', VIBES, 100, ink, w / 2, 1334, v='middle')
    d.ink('ADRIANA ȘI BOGDAN ILIE', SANS, 28, ink, 788, 1334, letters=.03, v='middle')
    d.ink('ȘI ALĂTURI DE NAȘII\nIULIA ȘI SEBASTIAN CREȚU', SANS, 29, ink, w / 2, 1394, letters=.05, spacing=.1)
    d.ink('VĂ INVITĂM LA CELEBRAREA', SANS, 29, ink, w / 2, 1516, letters=.05)
    d.ink('CĂSĂTORIEI NOASTRE', SANS, 30, ink, w / 2, 1566, letters=.5, maxw=860)
    d.ink('Cununia religioasă', VIBES, 98, ink, w / 2, 1634)
    d.ink('BISERICA SFINȚII MARTIRI BRÂNCOVENI\nORA 16:00', SANS, 29, ink, w / 2, 1764, letters=.04, spacing=.05)
    d.ink('Petrecerea', VIBES, 98, ink, w / 2, 1862)
    d.ink('RESTAURANT GRĂDINA DE VARĂ\nORA 19:30', SANS, 29, ink, 470, 1988, letters=.04, spacing=.05)
    d.ink('VĂ AȘTEPTĂM CU DRAG!', SANS, 30, ink, 420, 2106, letters=.06)
    d.ink('Vă rugăm să confirmați prezența\npână la data de 8 august: 0700 000 000', EDIT_IT, 34, ink, 340, 2196, spacing=.16)
    d.save('story', 'boho-phone-invitation')


# ---- welcome signs ----

@design
def welcome_white_roses():
    d = Board(BIG_SIGN, '#fdfefd')
    w, h = BIG_SIGN
    green, gold = '#3f5a24', '#b9874a'
    spread(d, 'paper-sage', 44)
    paint(d, 'white-roses-corner', 800, -150, 1700)
    paint(d, 'white-roses-side', w - 330, h + 30, 680, 'foot')
    d.ink('BUN VENIT', GOTHIC, 176, green, w / 2, 860, letters=.02)
    d.ink('la nunta noastră!', EDIT, 84, green, w / 2, 1050, letters=.1)
    d.ink('Monica și Tudor', VIBES, 330, green, 1120, 1130, maxw=1480)
    d.ink('12 IUNIE 2027', GOTHIC, 84, gold, w / 2, 1480, letters=.05)
    d.save('sign', 'welcome-white-roses', 76)


@design
def welcome_peach_peonies():
    d = Board(BIG_SIGN, '#ffffff')
    w, h = BIG_SIGN
    ink = '#1f1c1a'
    paint(d, 'peach-foot', 480, h + 20, 1060, 'foot')
    paint(d, 'peach-top', w - 320, -30, 700)
    d.ink('Bine ați venit', COPPER, 400, ink, 1150, 270, maxw=1560)
    d.ink('la nunta noastră!', SANS, 116, ink, 1210, 660)
    d.ink('Mara & Cosmin', COPPER, 280, ink, 1310, 850, maxw=1330)
    d.ink('25 septembrie 2027', SANS, 88, ink, 1310, 1200, letters=.02)
    d.save('sign', 'welcome-peach-peonies', 76)


# ---- christenings ----

def date_line(d, y, left, middle, right, ink, accent, font_name=SANS):
    """The day, the number in a circle and the month, with dots above and below"""
    w = d.w
    d.art('Circle', lambda a: disc(a, w / 2, y, 96, accent), 0)
    d.art('Dots', lambda a: [disc(a, w / 2 + s * (210 + i * 26), y + v, 6.5, accent) for s in (-1, 1) for v in (-66, 66) for i in range(14)], 0)
    d.ink(middle, ANTON, 112, '#ffffff', w / 2, y, v='middle')
    d.ink(left, BOLD, 50, ink, w / 2 - 378, y, v='middle', maxw=330)
    d.ink(right, BOLD, 50, ink, w / 2 + 378, y, v='middle', maxw=330)


@design
def balloon_teddy_christening():
    d = Board(CARD, '#fbf9f7')
    w, h = CARD
    green, brown = '#5f7150', '#7a6253'
    for x, y, s, flip in ((1130, 60, 480, False), (40, 800, 330, True), (1480, 1160, 420, False), (60, 1500, 400, True), (1390, 1940, 430, False), (690, 800, 290, False)):
        paint(d, 'cloud-rose', x, y, s, flip=flip)
    d.art('Cloud', lambda a: cloud(a, 1180, 640, 350, '#dfe5db'), 0)
    # a place for the photo of the child, in the form of a cloud
    d.picture(PHOTO, 890, 440, 560, 400, puffy(890, 440, 560, 400))
    paint(d, 'balloons-bunch', 260, -60, 660)
    paint(d, 'teddy-hanging', 410, 742, 400)
    d.ink('Alexandru', VIBES, 250, green, 1000, 960, maxw=760)
    for text, font_name, size, c, y in (('Împreună cu părinții mei,', PLAY, 44, brown, 1190), ('Alina și Fabian', BOLD, 42, brown, 1248), ('având alături nașii,', PLAY, 44, brown, 1304), ('Roxana și Mihai', BOLD, 42, brown, 1362), ('am plăcerea de a vă invita', PLAY, 44, brown, 1434)):
        d.ink(text, font_name, size, c, 860, y)
    for y in (1514, 1626):
        for x in (440, 1060):
            d.rule(x, y, 290, '#c9ad96', 5)
    d.ink('DUMINICĂ', PLAY, 50, brown, 440, 1572, v='middle', letters=.02, maxw=270)
    d.ink('22 AUGUST', GOTHIC, 104, green, w / 2, 1572, v='middle', maxw=310)
    d.ink('2027', PLAY, 56, brown, 1060, 1572, v='middle', letters=.06)
    d.ink('la botezul meu, care va avea loc la\nBiserica „Sfântul Nicolae”, ora 12:30.\nVom petrece apoi împreună la Restaurant „Grădina”,\nîncepând cu ora 15:00.', PLAY, 42, brown, w / 2, 1664, spacing=-.04)
    d.ink('Vă aștept cu drag!', VIBES, 92, green, w / 2, 1906)
    d.ink('Vă rugăm să confirmați participarea până la data de 1 august 2027.', PLAY, 30, brown, 700, 2032, maxw=1060)
    d.save('card', 'balloon-teddy-christening', 300)


@design
def pilot_teddy_christening():
    d = Board(CARD, '#fdfcf8')
    w, h = CARD
    green, rust = '#7f9455', '#a3571f'
    for x, y, s, flip in ((120, 200, 420, False), (1370, 220, 480, True), (430, 1690, 260, False), (150, 1790, 520, True), (1330, 1790, 560, False)):
        paint(d, 'cloud-sage', x, y, s, flip=flip, opacity=72)
    paint(d, 'leaf-wreath', w / 2, 20, 640)
    paint(d, 'teddy-sleeping', w / 2, 540, 370, 'foot')
    paint(d, 'soft-cloud', w / 2, 480, 520)
    paint(d, 'bunting-sage', 250, 600, 500)
    paint(d, 'bunting-sage', 1250, 600, 500, flip=True)
    d.ink('David Ioan', VIBES, 210, green, w / 2, 740, maxw=720)
    it = GARAMOND_IT
    d.ink('Sunt un prinț dintr-o poveste\ncare-abia a început,\nși v-aștept la sărbătoare,\nsă vă spun „Bine-ați venit!”', it, 50, rust, w / 2, 958, spacing=-.1)
    d.ink('Împreună cu părinții mei, Claudia și Cristian,\navând alături nașii, Emma și Daniel,\nam plăcerea de a vă invita', it, 50, rust, w / 2, 1200, spacing=-.1, maxw=1250)
    d.ink('Duminică   23 mai   2027', VIBES, 120, green, w / 2, 1380, maxw=1080)
    d.ink('la botezul meu, care va avea loc la\nBiserica „Sfinții Apostoli” la ora 13:30.\nVom sărbători apoi împreună la\nRestaurant „Livada”, începând cu ora 16:00.', it, 50, rust, w / 2, 1506, spacing=-.1, maxw=1250)
    d.ink('Vă aștept cu drag!', it, 54, rust, w / 2, 1746)
    paint(d, 'teddy-pilot', w / 2, h - 20, 320, 'foot')
    d.save('card', 'pilot-teddy-christening', 300)


@design
def heart_balloon_christening():
    d = Board(CARD, '#ffffff')
    w, h = CARD
    brown = '#9a5a22'
    paint(d, 'heart-balloons', 1160, 200, 760)
    paint(d, 'heart-balloon', 160, 1180, 290)
    paint(d, 'teddy-sitting', 1316, h - 50, 320, 'foot')
    d.ink('„CÂND ÎNGERII AU CÂNTAT,\nO RAZĂ DE SOARE\nÎN LUME A INTRAT”', PLAY, 42, brown, 440, 260, letters=.03, spacing=.14)
    d.ink('NOAH', ROMAN, 150, brown, 440, 510, letters=.03)
    d.ink('ANDREI', ROMAN, 150, brown, 440, 680, letters=.03)
    x = w / 2
    caps = dict(letters=.02, spacing=.03)
    d.ink('AM VENIT CA O MINUNE,\nMIC, CU PUMNII STRÂNȘI ȘI CALZI,\nȘI-AM ADUS LA MINE-N CASĂ\nRAZE, CÂNTEC ȘI SMARALDE.', PLAY, 42, brown, x, 936, **caps)
    d.ink('ÎMPREUNĂ CU PĂRINȚII MEI,', PLAY, 42, brown, x, 1204, letters=.02)
    d.ink('Andreea și Lucian', VIBES, 104, brown, x, 1240)
    d.ink('AVÂND ALĂTURI DRAGII MEI NAȘI,', PLAY, 42, brown, x, 1360, letters=.02)
    d.ink('Mirela și Petru', VIBES, 104, brown, x, 1410)
    d.ink('AM PLĂCEREA DE A VĂ INVITA ÎN DATA DE', PLAY, 42, brown, x, 1530, letters=.02)
    d.ink('29 AUGUST 2027', PLAY, 80, brown, x, 1592, letters=.03)
    d.ink('LA BOTEZUL MEU, CARE VA AVEA LOC LA\nBISERICA ÎNĂLȚAREA DOMNULUI, ORA 13:00.', PLAY, 40, brown, 690, 1706, **caps)
    d.ink('VOM PETRECE APOI ÎMPREUNĂ LA\nPENSIUNEA TEIUL, DE LA ORA 16:00.', PLAY, 40, brown, 640, 1828, **caps)
    d.ink('Vă aștept cu drag!', VIBES, 116, brown, 620, 1950)
    d.save('card', 'heart-balloon-christening', 300)


@design
def elephant_christening():
    d = Board(CARD, '#fdf3f2')
    w, h = CARD
    pink, olive = '#ef9aa8', '#75694a'
    spread(d, 'paper-pink', 64)
    paint(d, 'pink-flowers-sides', w / 2, 770, 1200, 'foot')
    paint(d, 'elephant-sitting', w / 2, 740, 700, 'foot')
    paint(d, 'pink-flowers-corner', 160, h + 10, 380, 'foot')
    paint(d, 'pink-flowers-corner', w - 160, h + 10, 380, 'foot', flip=True)
    d.ink('Sunt cel mai frumos dar pe care Dumnezeu\nl-a făcut părinților mei și mă numesc', SANS, 46, olive, w / 2, 806, spacing=-.1)
    d.ink('Emilia Maria', VIBES, 210, pink, w / 2, 950, maxw=800)
    d.ink('Dorind să vă cunosc, vă invit împreună cu mama și tata,', SANS, 46, olive, w / 2, 1160)
    d.ink('Ema și Cristi', BOLD, 44, olive, w / 2, 1222)
    d.ink('având alături nașii,', SANS, 46, olive, w / 2, 1278)
    d.ink('Alexandra și Daniel', BOLD, 44, olive, w / 2, 1340)
    date_line(d, 1492, 'DUMINICĂ', '13', 'IUNIE 2027', olive, pink)
    d.ink('la botezul meu, care va avea loc la Catedrala\n„Sfântul Mihail”, ora 12:00.', SANS, 46, olive, w / 2, 1624, spacing=-.1)
    d.ink('Vom petrece apoi împreună la Salonul „Povești”,\nîncepând cu ora 14:00.', SANS, 46, olive, w / 2, 1764, spacing=-.1)
    d.ink('Vă aștept cu drag!', SANS, 52, olive, w / 2, 1900)
    d.ink('Vă rugăm să confirmați prezența până la data de\n1 iunie, la telefon: 0700 000 000.', SANS, 32, olive, w / 2, 1984, spacing=-.1)
    d.save('card', 'elephant-christening', 300)


@design
def fairy_christening():
    d = Board(CARD, '#fdf6f8')
    w, h = CARD
    pink, brown = '#f08ea4', '#857056'
    spread(d, 'paper-pink', 34)
    paint(d, 'gold-dust', w / 2, 0, 1480)
    paint(d, 'flower-corner-top', 200, -20, 440)
    paint(d, 'butterfly', 120, 70, 210)
    paint(d, 'large-lilac-flower', 130, 1130, 440)
    paint(d, 'large-white-flower', 1410, 660, 330)
    paint(d, 'large-pink-flower', 1380, 1440, 430)
    paint(d, 'fairy-meadow', w / 2, h + 90, 1500, 'foot')
    for x, y, s in ((400, 120, 56), (980, 330, 50), (376, 1290, 54), (1190, 1440, 56)):
        paint(d, 'gold-star', x, y, s, 'middle')
    paint(d, 'pink-balloon', 455, 320, 150)
    paint(d, 'fairy-pink', 250, 520, 470)
    paint(d, 'fairy-lilac', 1190, 170, 480)
    paint(d, 'fairy-gold', 1310, 980, 420)
    paint(d, 'fairy-coral', 226, 1590, 410)
    x = 760
    d.ink('Sunt cel mai frumos dar\npe care Dumnezeu\nl-a făcut părinților mei\nși mă numesc', SANS, 42, brown, x - 20, 150, spacing=-.1)
    d.ink('Sofia', VIBES, 270, pink, x, 410)
    d.ink('Dorind să vă cunosc, vă invit\nîmpreună cu mama și tata,', SANS, 42, brown, x, 736, spacing=-.1)
    d.ink('Ema și Cristi', BOLD, 40, brown, x, 852)
    d.ink('având alături nașii,', SANS, 42, brown, x, 926)
    d.ink('Alexandra și Daniel', BOLD, 40, brown, x, 984)
    d.art('Circle', lambda a: disc(a, x, 1130, 74, pink), 0)
    d.art('Dots', lambda a: [disc(a, x + s * (116 + i * 20), 1130 + v, 5, pink) for s in (-1, 1) for v in (-46, 46) for i in range(12)], 0)
    d.ink('27', ANTON, 84, '#ffffff', x, 1130, v='middle')
    d.ink('DUMINICĂ', BOLD, 40, brown, x - 226, 1130, v='middle', maxw=220)
    d.ink('IUNIE 2027', BOLD, 40, brown, x + 226, 1130, v='middle', maxw=220)
    d.ink('la botezul meu, care va avea loc\nla Catedrala „Sfântul Mihail”,\nora 12:00.', SANS, 42, brown, x, 1236, spacing=-.1)
    d.ink('Vom petrece apoi împreună\nla Salonul „Povești”,\nîncepând cu ora 14:00.', SANS, 42, brown, x, 1410, spacing=-.1)
    d.ink('Vă aștept cu drag!', SANS, 46, brown, x, 1578)
    d.ink('Vă rugăm să confirmați prezența până la\ndata de 1 iunie, la telefon: 0700 000 000.', SANS, 28, brown, x, 1644, spacing=-.1)
    d.save('card', 'fairy-christening', 300)


@design
def blossom_christening():
    d = Board(CARD, '#fffaf3')
    w, h = CARD
    pink, brown = '#e98f88', '#85602f'
    spread(d, 'paper-blush', 70)
    paint(d, 'blossom-tree-left', 330, 0, 740, lock=True)
    paint(d, 'blossom-tree-right', w - 330, 0, 740, lock=True)
    d.picture(PHOTO, w / 2 - 275, 268, 550, 550, 'ellipse')
    paint(d, 'blossom-wreath', w / 2, 170, 800)
    d.ink('Sara', VIBES, 220, pink, w / 2, 950)
    d.ink('Cred că știți că m-am născut,\npe unii v-am și văzut.\nAzi vă chem, cu mic, cu mare,\nla întâia-mi sărbătoare.', GARAMOND_IT, 52, brown, w / 2, 1186, spacing=-.12, maxw=700)
    d.ink('Împreună cu părinții mei,\nLiana și Iosif,\nși nașii mei,\nAlexandra și Constantin', GARAMOND_IT, 52, brown, w / 2, 1436, spacing=-.12, maxw=700)
    d.art('Church', lambda a: church_icon(a, 440, 1742, 34, pink, 4), 0)
    d.art('Calendar', lambda a: (box(a, w / 2 - 34, 1708, 68, 62, 'none', 10, pink, 4), stroke(a, [(w / 2 - 34, 1730), (w / 2 + 34, 1730)], pink, 4), [disc(a, w / 2 - 18 + i % 3 * 18, 1742 + i // 3 * 14, 3.6, pink) for i in range(6)], [stroke(a, [(w / 2 + s, 1700), (w / 2 + s, 1714)], pink, 4) for s in (-16, 16)]), 0)
    d.art('Glasses', lambda a: glasses_icon(a, 1060, 1738, 34, pink, 4), 0)
    bold = PLAY
    d.ink('BISERICA\n„SF. NICOLAE”\nORA 11:00', bold, 34, brown, 440, 1792, spacing=-.06)
    d.ink('SÂMBĂTĂ\n8 MAI\n2027', bold, 34, brown, w / 2, 1792, spacing=-.06)
    d.ink('RESTAURANT\n„LIVADA”\nORA 14:30', bold, 34, brown, 1060, 1792, spacing=-.06)
    d.ink('Vă aștept cu drag!', GARAMOND_IT, 62, brown, w / 2, 1932)
    d.ink('Vă rugăm să confirmați participarea până la data de 20 aprilie: 0700 000 000', GARAMOND_IT, 38, brown, w / 2, 2024, maxw=940)
    d.save('card', 'blossom-christening', 300)
