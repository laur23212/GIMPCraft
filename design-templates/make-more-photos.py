# Designs with real photos, cut out and laid over large letters, and with old paintings of flowers.
# make-more-templates.py reads this file, it does not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: pictures/SOURCES.md tells who made the photos. All of them are free for everybody (CC0 or public domain)
rules:   nobody in a photo is made fun of
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | more templates | created
"""


# ---- posters ----

@design
def bloom():
    d = Board(POSTER, '#f4d6cf')
    green, wine = '#1f4a3a', '#8c1f3f'
    d.grain(.04)
    d.ink('BL', ANTON, 900, green, 96, 200, 'left', tall=760)
    d.ink('M', ANTON, 900, green, W - 96, 1080, 'right', tall=760)
    d.place('gerbera', 760, 130, 900, shadow=(10, 26, '#5a2030', 26, .35))
    d.place('calendula', 60, 1010, 900, shadow=(10, 26, '#5a2030', 26, .35))
    d.ink('A flower shop with\nopinions about vases', EDIT_IT, 124, wine, 100, 1980, 'left', spacing=-.2)
    d.rule(W / 2, 2280, W - 200, green, 5)
    d.ink('OPENS 1 MARCH', SAIRA, 72, green, 100, 2318, 'left', letters=.04)
    d.ink('12 MAIN STREET', SAIRA, 72, green, W - 100, 2318, 'right', letters=.04)
    d.save('poster', 'bloom', 150)


@design
def the_raven():
    d = Board(POSTER, '#c9c2b2')
    ink, bone, red = '#14110f', '#f2ead8', '#a8261c'
    d.grain(.09)
    d.art('Moon', lambda a: disc(a, 1060, 1010, 620, bone), 0)
    d.ink('NEVER', GOTHIC, 900, ink, W / 2, 130, fit=1560)
    d.place('raven', 360, 640, 1180, gray=True, levels=(.0, .62, 1.15))
    d.ink('MORE', GOTHIC, 900, red, W / 2, 1780, fit=1560)
    d.ink('Edgar\nAllan Poe,\nread aloud\nin the dark', EDIT_IT, 92, ink, 90, 1180, 'left', spacing=-.14)
    d.rect(0, 2370, W, 120, ink, 'Band')
    d.ink('31 OCTOBER, NINE IN THE EVENING', SAIRA, 58, bone, 100, 2425, 'left', 'middle', letters=.06)
    d.ink('THE TOWN LIBRARY', SAIRA, 58, bone, W - 100, 2425, 'right', 'middle', letters=.06)
    d.save('poster', 'nevermore', 150)


@design
def wild_fox():
    d = Board(POSTER, '#f2b632')
    ink, cream = '#1c2b22', '#fff7e3'
    d.grain(.05)
    d.art('Sun', lambda a: disc(a, W / 2, 1010, 640, '#f6cc6a'), 0)
    d.place('fox', 260, 560, 1330)
    d.ink('WILD', ANTON, 900, ink, W / 2, 1450, fit=1560)
    d.ink('at the edge\nof town', SURF, 170, cream, 120, 130, 'left', spacing=-.24)
    d.ink('A WALK WITH A\nBIOLOGIST WHO\nWHISPERS', SAIRA, 72, ink, W - 110, 150, 'right', spacing=-.16)
    d.ink('Sunday 5 October, 6 am. Yes, six. The fox does not wait.', GROT, 60, ink, W / 2, 2330, maxw=1540)
    d.save('poster', 'wild', 150)


@design
def write_it_down():
    d = Board(POSTER, '#e9e1d0')
    red, ink = '#d3281c', '#1b1717'
    d.grain(.05)
    d.ink('WRITE', SLAB, 700, red, W / 2, 130, fit=1560)
    d.ink('it down', PLAY_IT, 360, ink, W - 110, 530, 'right')
    d.art('Sheet', lambda a: (shade(a, 560, 870, 760, 640), box(a, 560, 870, 760, 700, '#fffdf6')), 0)
    d.ink('It was a dark and stormy\nnight, but we had cake,\nfourteen chairs and one\nrule: nobody apologizes\nbefore reading.', TYPED, 50, ink, 610, 930, 'left', spacing=.12)
    d.place('typewriter', 130, 1180, 1500)
    d.ink('EIGHT TUESDAYS OF WRITING TOGETHER', SAIRA, 84, ink, W / 2, 2210, fit=1560)
    d.ink('From 14 January, 6 pm, in the back room of the bookshop. Sign up: yourbookshop.com', TYPED, 40, ink, W / 2, 2340, maxw=1560)
    d.save('poster', 'write-it-down', 150)


@design
def slow_photos():
    d = Board(POSTER, '#dfe3dc')
    ink, orange = '#191b1a', '#f0531c'
    d.grain(.05)
    d.art('Circle', lambda a: disc(a, W / 2, 1180, 700, orange), 0)
    d.ink('SLOW', GOTHIC, 900, ink, 90, 110, 'left', fit=1574)
    d.place('oldcam', 420, 480, 900, shadow=(20, 40, '#3a1204', 40, .4))
    d.ink('photos', EDIT_IT, 520, '#ffffff', W / 2, 1560, fit=1500)
    for x, text, align in ((90, '12 PICTURES.\nNO DELETE BUTTON.', 'left'), (W - 90, 'FILM PHOTOGRAPHY\nFOR BEGINNERS', 'right')):
        d.ink(text, SPACE, 50, ink, x, 2110, align, spacing=-.1)
    d.rule(W / 2, 2260, 1574, ink, 6)
    d.ink('Four Saturdays in May. Cameras are here, patience you bring.', GROT_TEXT, 56, ink, W / 2, 2310, maxw=1574)
    d.save('poster', 'slow-photos', 150)


@design
def on_air():
    d = Board(POSTER, '#f07a2c')
    cream, teal = '#fff3dc', '#12464f'
    d.grain(.06)
    d.art('Waves', lambda a: arcs(a, W / 2, 1420, 520, 105, 12, ['#f59a4a', '#e8671c'], 54), 0)
    d.ink('ON AIR', ARCADE, 400, cream, W / 2, 180, fit=1500)
    d.ink('from a kitchen', SURF, 200, teal, W / 2, 500)
    d.place('radio', 240, 940, 1280, shadow=(16, 46, '#5a1c00', 44, .45))
    d.ink('107.4', ANTON, 340, cream, 110, 1950, 'left', tall=250)
    d.ink('Neighborhood radio.\nBad jokes from 7,\ngood music from 8.', GROT, 72, teal, 960, 1960, 'left', spacing=-.12)
    d.ink('EVERY WEEKDAY · CALL US: 0700 000 000', SPACE, 48, teal, W / 2, 2340, fit=1534)
    d.save('poster', 'on-air', 150)


@design
def kind_of_cool():
    d = Board(POSTER, '#d5231b')
    ink, cream = '#120d0d', '#f5efe4'
    d.grain(.05)
    d.ink('KIND OF', GOTHIC, 700, ink, 80, 90, 'left', fit=1594)
    d.place('glasses', -60, 640, 1900, gray=True, levels=(.05, .9, 1.05))
    d.ink('COOL', ANTON, 900, cream, 80, 2400, 'left', 'foot', fit=1594)
    d.ink('NEW GLASSES\nARE HERE', SAIRA, 76, cream, 90, 860, 'left', spacing=-.16)

    def signs(a):
        for t in (-70, -42, -14):
            p = polar(1130, 900, t, 40)
            stroke(a, [polar(1250, 830, t, 60), polar(1250, 830, t, 190)], cream, 22)
    d.art('Signs', signs, 2.0)
    d.save('poster', 'kind-of-cool', 150)


@design
def faces():
    d = Board(POSTER, '#1c3fd0')
    cream, yellow = '#f6f0e2', '#ffd23f'
    d.grain(.05)
    d.ink('FACES', ANTON, 900, cream, W / 2, 120, fit=1574)
    d.place('beard', 330, 520, 1180, gray=True, levels=(.03, .82, 1.1))
    d.ink('that tell', EDIT_IT, 330, yellow, 90, 1720, 'left')
    d.ink('everything', EDIT_IT, 330, yellow, W - 90, 1950, 'right', maxw=1500)
    d.ink('Portraits in black and white', GROT, 54, cream, 90, 2330, 'left')
    d.ink('Until 30 June, free on Sundays', GROT, 54, cream, W - 90, 2330, 'right')
    d.save('poster', 'faces', 150)


@design
def unplugged():
    d = Board(POSTER, '#234034')
    cream, amber = '#f5e8cd', '#e9a23b'
    d.grain(.06)
    d.art('Arch', lambda a: a.path('M377 2480V1100a500 500 0 0 1 1000 0V2480Z', amber), 0)
    d.ink('UN', GOTHIC, 900, cream, 90, 140, 'left', tall=640)
    d.ink('PLUGGED', GOTHIC, 500, cream, 90, 850, 'left', fit=1574)
    d.place('guitar', 560, 420, 640, shadow=(14, 30, '#0f1c16', 36, .5))
    d.ink('one guitar,\ntwo voices', SURF, 150, cream, 1650, 190, 'right', spacing=-.24)
    d.rect(0, 2140, W, 340, '#234034', 'Band')
    d.ink('THURSDAY 9 MAY', ANTON, 150, cream, 90, 2190, 'left')
    d.ink('8 PM', ANTON, 150, amber, W - 90, 2190, 'right')
    d.ink('Candles, carpets, and nobody shouts over the songs. The Attic, 12 Main Street', GROT_TEXT, 50, cream, W / 2, 2380, maxw=1574)
    d.save('poster', 'unplugged', 150)


@design
def kingfisher():
    d = Board(POSTER, '#f3efe2')
    blue, rust = '#0d5c78', '#d4622a'
    d.grain(.04)
    d.art('Circle', lambda a: disc(a, 1010, 1080, 640, '#cfe3e2'), 0)
    d.ink('BIRDS', SLAB, 500, blue, 90, 120, 'left', fit=1574)
    d.place('kingfisher', 420, 470, 1130)
    d.ink('worth getting\nup for', PLAY_IT, 190, rust, 90, 1890, 'left', spacing=-.26)
    d.ink('A TALK WITH\nMANY PICTURES\nAND ONE OWL', SAIRA, 76, blue, W - 90, 1920, 'right', spacing=-.16)
    d.rule(W / 2, 2270, 1574, blue, 6)
    d.ink('12 April, 6 pm, the Natural History Museum. Children may ask first.', GROT_TEXT, 52, blue, W / 2, 2316, maxw=1574)
    d.save('poster', 'birds', 150)


@design
def good_boy():
    d = Board(POSTER, '#8fd0c4')
    ink, cream, red = '#17312e', '#fff8ea', '#e8472f'
    d.grain(.04)
    d.ink('GOOD', GROT, 700, cream, W / 2, 110, fit=1590, letters=-.05)
    d.place('shiba', 230, 640, 1290)
    d.rect(0, 1990, W, 490, ink, 'Band')
    d.ink('BOY', GROT, 700, red, W / 2, 1650, tall=440, letters=-.05)
    d.ink('Adoption day: 23 dogs, 9 cats, one very calm turtle', GROT, 62, cream, W / 2, 2190, maxw=1560)
    d.ink('Saturday 11 am to 5 pm, the shelter behind the old mill', GROT_TEXT, 54, cream, W / 2, 2290, maxw=1560)
    d.ink('Bring a leash and an open mind.', GROT_TEXT, 54, '#8fd0c4', W / 2, 2370)
    d.save('poster', 'good-boy', 150)


@design
def kyoto():
    d = Board(POSTER, '#f3ead7')
    red, ink = '#d5361d', '#1b1614'
    d.grain(.04)
    cols = 5
    gap, x0 = 22, 90
    w = (W - 2 * x0 - gap * (cols - 1)) / cols
    d.picture('kyoto', x0, 620, W - 2 * x0, 1400)
    d.art('Panels', lambda a: ([box(a, x0 + i * (w + gap) - gap, 600, gap, 1440, '#f3ead7') for i in range(1, cols)],
                               [box(a, x0 + i * (w + gap) - 1, 600 if up else 2040 - cut, w + 2, cut, '#f3ead7') for i, up, cut in
                                ((0, 1, 240), (0, 0, 60), (1, 1, 110), (1, 0, 220), (2, 1, 30), (2, 0, 90), (3, 1, 160), (3, 0, 30), (4, 1, 60), (4, 0, 260))]), 0)
    d.ink('KYOTO', ANTON, 700, red, W / 2, 100, fit=W - 2 * x0)
    d.ink('Ten thousand gates.\nWalk slowly.', PLAY, 96, ink, x0, 2110, 'left', spacing=-.14)
    d.ink('NIGHT TRAINS, SMALL INNS,\nNO GROUPS LARGER THAN SIX', SPACE, 44, ink, W - x0, 2124, 'right', spacing=-.08)
    d.rule(W / 2, 2330, W - 2 * x0, ink, 5)
    d.ink('yourtravel.com', SPACE, 44, ink, x0, 2362, 'left')
    d.ink('from 1 490 €', SPACE, 44, red, W - x0, 2362, 'right')
    d.save('poster', 'kyoto', 150)


@design
def night_walk():
    d = Board(POSTER, '#0b1420')
    cream = '#fbf3df'
    d.full('stars', (.5, .5))
    d.ink('Look', EDIT_IT, 520, cream, W / 2, 180)
    d.ink('UP', ANTON, 900, cream, W / 2, 620, tall=560)
    d.ink('A night walk with a telescope\nand hot chocolate', PLAY, 84, cream, W / 2, 1290, spacing=-.1)
    d.rect(W / 2 - 520, 2090, 1040, 130, cream, 'Label', 65)
    d.ink('FRIDAY 15 AUGUST, 10 PM', SPACE, 56, '#0b1420', W / 2, 2156, v='middle')
    d.ink('Meet at the last bus stop. Dress for the stars, they are cold.', GROT_TEXT, 50, cream, W / 2, 2280, maxw=1560)
    d.save('poster', 'look-up', 150)


@design
def field_guide():
    d = Board(POSTER, '#f5eeda')
    ink, green = '#3b3222', '#4c5f3a'
    d.grain(.04)

    def lines(a):
        for k, w in ((70, 6), (88, 2)):
            box(a, k, k, W - 2 * k, H - 2 * k, 'none', 0, ink, w)
        for i in (1, 2):
            stroke(a, [(140, 560 + i * 600), (W - 140, 560 + i * 600)], '#b9ab88', 2)
    d.art('Lines', lines, 0)
    d.ink('Wild Flowers', BLACKLETTER, 260, ink, W / 2, 160, maxw=1400)
    d.ink('TWELVE THAT GROW WITHOUT ASKING ANYBODY', ROMAN, 50, green, W / 2, 440, letters=.1, maxw=1400)
    names = (('foxglove', 'Foxglove'), ('common-poppy', 'Poppy'), ('cornflower', 'Cornflower'), ('oxeye-daisy', 'Ox-eye daisy'),
             ('spear-thistle', 'Thistle'), ('chicory', 'Chicory'), ('common-mallow', 'Mallow'), ('meadow-cranesbill', 'Cranesbill'),
             ('cow-parsley', 'Cow parsley'), ('corncockle', 'Corncockle'), ('common-toadflax', 'Toadflax'), ('devils-bit-scabious', 'Scabious'))
    for i, (name, text) in enumerate(names):
        x, y = 290 + (i % 4) * 392, 1070 + (i // 4) * 600
        d.hulme(name, x, y, 470)
        d.ink(text, GARAMOND_IT, 50, ink, x, y + 24)
    d.save('poster', 'wild-flowers', 150)


@design
def town_library():
    d = Board(POSTER, '#0f4c45')
    cream, coral = '#f7ecd4', '#f2694a'
    d.grain(.05)
    d.ink('READ', SLAB, 700, cream, W / 2, 120, fit=1574)
    d.ink('MORE', SLAB, 700, coral, W / 2, 610, fit=1574)
    d.ink('BOOKS', SLAB, 700, cream, W / 2, 1090, fit=1574)
    d.place('books', 367, 1230, 1020, shadow=(16, 40, '#04201c', 36, .55))
    d.ink('Take five. Bring them back, or tell us a good story.', SOFT_IT, 78, cream, W / 2, 2230, maxw=1560)
    d.ink('THE TOWN LIBRARY · OPEN FROM 9 TO 9', SPACE, 50, coral, W / 2, 2360, fit=1200)
    d.save('poster', 'read-more-books', 150)


# ---- posts ----

@design
def pasta_thursday():
    d = Board(POST, '#f4e8cf')
    red, ink = '#c9301c', '#2a1712'
    d.grain(.03)
    d.art('Stripes', lambda a: stripes(a, -10, 900, 1100, 500, 11, '#e9513a'), 0)
    d.ink('PASTA', ANTON, 400, red, 540, 70, fit=960)
    d.ink('Thursday', SURF, 150, ink, 540, 420)
    d.place('clams', 150, 560, 780, shadow=(10, 26, '#3a120a', 30, .45))
    d.art('Price', lambda a: a.path(burst_path(170, 1170, 18, 108, 134), ink), 0)
    d.ink('12 €\nwith wine', BALOO, 46, '#f4e8cf', 170, 1170, v='middle', spacing=-.3)
    d.save('instagram-post', 'pasta-thursday')


@design
def spritz_hour():
    d = Board(POST, '#ffb199')
    red, cream = '#d6321d', '#fff4e4'
    d.grain(.03)
    d.art('Sun', lambda a: (sunrays(a, 540, 760, 24, 330, 1200, '#ffc0ab'), disc(a, 540, 760, 360, '#ff7f50')), 0)
    d.ink('SPRITZ', ABRIL, 300, red, 540, 70, fit=940)
    d.place('spritz', 330, 290, 420, shadow=(12, 20, '#8a1c08', 30, .3))
    d.ink('o’clock', SURF, 160, cream, 540, 1080)
    d.ink('EVERY DAY, FIVE TO SEVEN', SPACE, 36, red, 540, 1262, letters=.08)
    d.save('instagram-post', 'spritz-oclock')


@design
def morning_cup():
    d = Board(POST, '#eef0e6')
    ink = '#23302a'
    d.art('Stripes', lambda a: stripes(a, -34, -10, 1148, 1370, 9, '#c4d3bd'), 0)
    d.place('coffeedots', 235, 200, 610, shadow=(14, 26, '#23302a', 30, .35))
    d.ink('First sip,', EDIT_IT, 190, ink, 540, 850, letters=-.02)
    d.ink('then talk to me', EDIT, 130, ink, 540, 1060, letters=-.02)
    d.art('Label', lambda a: a.path(ring_path(540, 120, 210, 56), '#eef0e6', ink, 3), 0)
    d.ink('YOUR CAFÉ\n12 MAIN STREET', SANS, 26, ink, 540, 120, v='middle', letters=.08)
    d.ink('OPEN AT SEVEN, KIND FROM EIGHT', SANS, 32, ink, 540, 1262, letters=.16)
    d.save('instagram-post', 'first-sip')


@design
def egg_hunt():
    d = Board(POST, '#f8d9e3')
    green, plum = '#3f7a4e', '#7a2c57'
    d.ink('EGG', PUFF, 420, plum, 540, 60, fit=740)
    d.ink('hunt', SURF, 230, '#ffffff', 540, 370)
    d.art('Hill', lambda a: hills(a, 1090, 40, '#8cc27a', 2), 0)
    d.place('egg', 370, 640, 350, turn=9, shadow=(10, 24, '#5a2040', 26, .3))

    def grass(a):
        for i in range(150):
            x = a.r.uniform(-20, 1100)
            h = a.r.uniform(60, 200) * (1.25 if 250 < x < 830 else .8)
            a.line([(x, 1370), (x + a.r.uniform(-16, 16), 1370 - h - 90), (x + a.r.uniform(-46, 46), 1370 - h * 1.5 - 90)], 17, 3, a.r.choice((green, '#5a9a5c', '#7ab56a')))
    d.art('Grass', grass, 0, seed=3)
    d.rect(150, 1186, 780, 104, '#ffffff', 'Label', 52)
    d.ink('SUNDAY AT TEN, THE PARK', BALOO, 48, plum, 540, 1240, v='middle')
    d.save('instagram-post', 'egg-hunt')


@design
def walk_more():
    d = Board(POST, '#cdf14a')
    ink = '#17191a'
    d.grain(.03)
    d.ink('WALK', ANTON, 500, ink, 540, 60, fit=980)
    d.place('sneakers', 170, 330, 740, shadow=(10, 30, '#3a4a00', 30, .4))
    d.ink('it off', SURF, 200, ink, 90, 1060, 'left')
    d.ink('New canvas shoes,\nall sizes, 49 €', GROT, 50, ink, 990, 1160, 'right')
    d.save('instagram-post', 'walk-it-off')


@design
def tomatoes_today():
    d = Board(POST, '#fbeedd')
    red, green = '#d8321f', '#2f5a35'
    d.ink('RIPE', SLAB, 400, red, 60, 60, 'left', fit=960)
    d.place('tomatoes', 290, 310, 690, shadow=(10, 26, '#5a2a1a', 30, .4))
    d.ink('today,', SOFT_IT, 170, green, 60, 1020, 'left')
    d.ink('soup tomorrow', SOFT_IT, 120, green, 60, 1172, 'left')
    d.ink('THE MARKET\nSATURDAY, 8 - 13', SPACE, 34, green, 1010, 1200, 'right', spacing=-.05)
    d.save('instagram-post', 'ripe-today')


@design
def handmade_soap():
    d = Board(POST, '#e7d9c4')
    brown = '#54301c'
    d.grain(.03)
    d.art('Arch', lambda a: a.path('M170 1350V640a370 370 0 0 1 740 0V1350Z', '#f6eee0'), 0)
    d.ink('Made by hand,', EDIT, 110, brown, 540, 90)
    d.ink('smells like a forest', EDIT_IT, 110, brown, 540, 200)
    d.art('Leaves', lambda a: (a.sprig([(300, 1090), (230, 860), (300, 620)], '#7d8a5c', 130, 11, .34, 46, thick=8), a.olive([(800, 1080), (860, 880), (790, 680)], '#8c9a6c', '#5a5a3a', 110, 9, thick=7)), 0, seed=5)
    d.place('soap', 250, 540, 590, shadow=(14, 40, '#54301c', 36, .4))
    d.ink('Olive, pine and nothing else', SANS, 44, brown, 540, 1172, letters=.04)
    d.ink('8 €', EDIT, 90, brown, 540, 1246)
    d.save('instagram-post', 'handmade-soap')


@design
def summer_glass():
    d = Board(POST, '#1e9fb4')
    cream, coral = '#fff5e0', '#ff6a3d'

    def sea(a):
        box(a, -20, -20, 1120, 800, '#ffc98a')
        for y, c in ((740, '#2fb0c0'), (850, '#1e9fb4'), (980, '#178a9f'), (1120, '#0f7489')):
            a.path(smooth([(x, y + 22 * math.sin(x / 90 + y)) for x in range(-60, 1180, 60)]) + 'V1400H-60Z', c)
    d.place('orangetea', 165, 200, 750)
    layer = d.image.get_layers()[0]
    s = d.art('Sea', sea, 0)
    d.image.reorder_item(s, None, 1)
    d.ink('SUMMER', ANTON, 330, cream, 540, 880, fit=960)
    d.ink('served cold', SURF, 130, '#ffd98a', 540, 1170)
    d.save('instagram-post', 'served-cold')


@design
def to_be_read():
    d = Board(POST, '#f3b9a4')
    ink = '#3a1626'
    d.grain(.03)
    d.place('books', 60, 640, 960, shadow=(10, 30, '#6a2a20', 30, .4))
    d.ink('To be read', SOFT, 170, ink, 540, 80, maxw=940, letters=-.03)
    d.ink('before I buy new ones (I will not)', SOFT_IT, 54, ink, 540, 262)
    d.ink('1. The one everybody talks about\n2. The one with the blue cover\n3. The one from my sister, since 2019', GROT_TEXT, 46, ink, 96, 380, 'left', spacing=.14)
    d.save('instagram-post', 'to-be-read')


@design
def lift_something():
    d = Board(POST, '#15161a')
    lime = '#d4ff3a'
    d.grain(.05)
    d.ink('LIFT', ANTON, 700, lime, 540, 60, fit=980)
    d.place('dumbbells', 110, 470, 860, shadow=(0, 24, '#000000', 26, .7))
    d.ink('SOMETHING HEAVIER\nTHAN YOUR PHONE', ANTON, 104, '#ffffff', 540, 990, spacing=-.18, maxw=820)
    d.ink('First week free · yourgym.com', GROT, 42, lime, 540, 1272)
    d.save('instagram-post', 'lift-something')


# ---- stories ----

@design
def venice_story():
    d = Board(STORY_PAGE, '#101a33')
    cream = '#fff3da'
    d.full('venice', (.45, .5))
    d.ink('Venice', EDIT_IT, 330, cream, 540, 200, maxw=940)
    d.ink('AFTER THE LAST TOURIST', SANS, 44, cream, 540, 540, letters=.24)
    d.ink('45.4° N, 12.3° E', TYPED, 40, cream, 540, 1690)
    d.ink('swipe for the dinner', HAND, 74, cream, 540, 1760)
    d.save('story', 'venice-by-night')


@design
def reminder():
    d = Board(STORY_PAGE, '#c6d8e8')
    d.full('card-sky-06', (.5, .5))

    def window(a):
        shade(a, 170, 760, 740, 420, 44)
        box(a, 170, 760, 740, 420, '#ffffff', 44)
        box(a, 170, 1050, 740, 3, '#d6dbe2')
        box(a, 538, 1050, 3, 130, '#d6dbe2')
    d.art('Window', window, 0)
    d.ink('Drink some water?', GROT, 60, '#17202c', 540, 830)
    d.ink('Also call your grandmother.', GROT_TEXT, 44, '#5a6472', 540, 930)
    d.ink('Later', GROT_TEXT, 48, '#2f6fd8', 354, 1116, v='middle')
    d.ink('Now', GROT, 48, '#2f6fd8', 725, 1116, v='middle')
    d.save('story', 'small-reminder')


# ---- videos ----

@design
def worth_it():
    d = Board(THUMB, '#f7d038')
    ink = '#141414'
    d.art('Rays', lambda a: sunrays(a, 920, 360, 26, 0, 1200, '#fbdc62'), 0)
    d.place('headphones', 640, 40, 600)
    d.ink('WORTH', ANTON, 230, ink, 50, 60, 'left', fit=590)
    d.ink('IT?', ANTON, 330, '#e02b20', 50, 300, 'left', tall=250)
    d.rect(280, 440, 330, 104, ink, 'Label')
    d.ink('399 €', ANTON, 90, '#f7d038', 445, 493, v='middle')
    d.ink('I wore them for 100 days', GROT, 44, ink, 54, 610, 'left')
    d.save('thumbnail', 'worth-it')


@design
def did_you_hear():
    d = Board(THUMB, '#2432d9')
    d.art('Dots', lambda a: halftone(a, 640, 0, 640, 720, 28, '#3f4cf0', 180), 0)
    d.place('laugh', 560, 60, 760)
    d.ink('Did you', SURF, 130, '#ffffff', 54, 60, 'left')
    d.ink('HEAR', SPEED, 260, '#ffe14d', 44, 230, 'left', fit=540)
    d.ink('THAT?!', SPEED, 260, '#ffe14d', 44, d.last[3] + 22, 'left', fit=540)
    d.rect(50, 610, 380, 70, '#ff3d5a', 'Label')
    d.ink('NEWS OF THE WEEK', SAIRA, 46, '#ffffff', 240, 645, v='middle')
    d.save('thumbnail', 'did-you-hear')


@design
def old_camera():
    d = Board(THUMB, '#efe6d6')
    red = '#d8321f'
    d.art('Circle', lambda a: disc(a, 940, 380, 330, red), 0)
    d.place('oldcam', 730, 30, 470, shadow=(10, 20, '#5a1008', 24, .4))
    d.ink('1957', ANTON, 330, '#1b1717', 50, 70, 'left', fit=620)
    d.ink('vs. my phone', SURF, 120, red, 54, 440, 'left', maxw=540)
    d.ink('One camera is older than my father.', GROT, 38, '#1b1717', 58, 616, 'left')
    d.save('thumbnail', 'old-vs-new')


# ---- cards and pages with the old paintings ----

@design
def wildflower_thanks():
    d = Board((1500, 1050), '#fbf7ec')
    ink = '#4a3b28'
    d.grain(.03)
    for name, x, tall, flip in (('foxglove', 110, 560, False), ('common-poppy', 300, 500, False), ('cornflower', 470, 430, False), ('cow-parsley', 640, 400, False), ('oxeye-daisy', 800, 380, True),
                                ('meadow-cranesbill', 960, 400, False), ('chicory', 1110, 450, True), ('common-mallow', 1260, 480, False), ('spear-thistle', 1410, 560, True)):
        d.hulme(name, x, 1062, tall, flip)
    d.ink('Thank you', VIBES, 230, ink, 750, 150)
    d.ink('FOR EVERYTHING THAT GREW THIS YEAR', ROMAN, 34, ink, 750, 450, letters=.16)
    d.save('card', 'wildflower-thank-you', 215)


@design
def wildflower_wedding():
    d = Board((1000, 1400), '#fdfaf1')
    ink, green = '#453a2a', '#5c6b48'
    for name, x, y, tall, turn, flip in (('cow-parsley', 90, 395, 420, 158, False), ('foxglove', 215, 330, 350, 170, False), ('field-scabious', 330, 230, 270, 184, False),
                                         ('cow-parsley', 910, 395, 420, -158, True), ('chicory', 790, 330, 350, -170, True), ('oxeye-daisy', 670, 220, 260, -184, True)):
        d.hulme(name, x, y, tall, flip, turn)
    for name, x, tall, flip in (('musk-mallow', 90, 390, False), ('harebell', 230, 330, False), ('oxeye-daisy', 360, 270, False), ('cuckooflower', 640, 270, True), ('cornflower', 770, 330, True), ('common-mallow', 910, 390, True)):
        d.hulme(name, x, 1410, tall, flip)
    d.lines(500, 455, (('TOGETHER WITH THEIR FAMILIES', ROMAN, 22, green, .18, 40), ('Clara', VIBES, 150, ink, 0, 4), ('and', GARAMOND_IT, 44, green, 0, 10), ('Victor', VIBES, 150, ink, 0, 34),
                       ('invite you to their wedding', GARAMOND_IT, 44, ink, 0, 22), ('14 JUNE 2027, FOUR O’CLOCK', ROMAN, 28, ink, .1, 16), ('The meadow behind the mill', GARAMOND_IT, 42, ink, 0, 0)), maxw=800)
    d.save('card', 'wildflower-wedding', 200)


@design
def poppy_letter():
    d = Board(PAGE_A4, '#fcf8ee')
    ink = '#4a3b28'
    for name, x, y, tall, flip in (('common-poppy', 190, 2350, 640, False), ('cornflower', 400, 2350, 460, False), ('oxeye-daisy', 560, 2350, 340, False)):
        d.hulme(name, x, y, tall, flip)
    d.ink('A letter', PLAY_IT, 110, '#b8261c', 150, 170, 'left')
    d.ink('Write here what does not fit into a message.\n\nChange the letters, the size and the color as\nyou like, or print the page empty and take\na pen.', GARAMOND, 56, ink, 150, 380, 'left', spacing=.06)
    d.ink('Yours,\nAna', VIBES, 120, ink, 1480, 1980, 'right', spacing=-.2)
    d.save('document', 'poppy-letter', 200)


@design
def wanted():
    d = Board(POSTER, '#dcc08c')
    ink, paper = '#2f1f12', '#f1dfb6'
    d.grain(.08)

    def old(a):
        glow(a, W / 2, 1200, 1500, paper, .95)
        for x, y, r in ((160, 2200, 300), (1600, 260, 340), (1500, 2350, 260), (90, 420, 240), (900, 60, 300)):
            glow(a, x, y, r, '#a9803f', .32)
        for y in (150, 660, 1950):
            a.line([(110, y), (W / 2, y + 5), (W - 110, y - 2)], 15, 12, ink, swell=5)
        for i in range(3):
            for side in (-1, 1):
                a.path(star_path(W / 2 + side * (470 + i * 66), 92, 25), ink)
        box(a, 150, 710, W - 300, 1180, ink)
    d.art('Old paper', old, 2.4, seed=7)
    d.ink('THE SLIPPER NEWS', SAIRA, 72, ink, W / 2, 92, v='middle', letters=.18)
    d.ink('WANTED', SLAB, 420, ink, W / 2, 205, fit=1500)
    d.ink('FOR EATING ONE SLIPPER, THE LEFT ONE', SAIRA, 72, ink, W / 2, 575, letters=.06)
    d.picture('card-puppy-02', 174, 734, W - 348, 1132, focus=(.5, .35), gray=True)
    layer = d.outside()[-1]
    layer.colorize_hsl(36, 34, 6)
    d.ink('BRUNO, FOUR MONTHS OLD', SAIRA, 120, ink, W / 2, 2000, maxw=1500, letters=.03)
    d.art('Bar', lambda a: box(a, 150, 2140, W - 300, 150, ink), 2.4)
    d.ink('REWARD: ONE NEW SLIPPER', SLAB, 90, paper, W / 2, 2216, v='middle', maxw=1360)
    d.ink('HE IS NOT SORRY. CALL 0700 000 000', SAIRA, 72, ink, W / 2, 2335, letters=.06)
    d.save('poster', 'wanted', 150)
