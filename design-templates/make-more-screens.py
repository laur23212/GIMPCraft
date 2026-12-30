# Pictures for videos, posts and stories. make-more-templates.py reads this file, it does not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | more templates | created
"""


# ---- YouTube, 16:9 ----

@design
def game_review():
    d = Board(THUMB, '#0b1030')
    cyan, pink = '#35e0ff', '#ff3d8b'
    d.picture('castle-night', 640, 0, 720, 720, focus=(.62, .5))

    def slope(a):
        poly(a, [(-40, -40), (810, -40), (590, 760), (-40, 760)], '#0b1030')
        poly(a, [(810, -40), (842, -40), (622, 760), (590, 760)], cyan)
        poly(a, [(866, -40), (880, -40), (660, 760), (646, 760)], pink)
        halftone(a, 0, 430, 520, 330, 24, '#1a2358', -90)
    d.art('Slope', slope, 0)
    d.ink('GAME', SPEED, 200, '#ffffff', 50, 70, 'left', fit=560)
    d.ink('REVIEW', SPEED, 200, cyan, 50, d.last[3] + 24, 'left', fit=560)
    d.rect(50, 470, 330, 62, pink, 'Bar')
    d.ink('NO SPOILERS', SAIRA, 40, '#ffffff', 215, 501, v='middle', letters=.06)
    d.art('Gamepad', lambda a: at(a, 440, 610, lambda: gamepad(a, 0, 0, 120, '#ffffff', '#0b1030'), 1, -14), 0)

    def badge(a):
        disc(a, 1130, 570, 118, '#0b1030')
        disc(a, 1130, 570, 100, '#ffd23f')
    d.art('Badge', badge, 0)
    d.ink('8.5', SPEED, 110, '#0b1030', 1128, 562, v='middle')
    d.save('thumbnail', 'game-review')


@design
def versus():
    d = Board(THUMB, '#ff4b2b')

    def back(a):
        poly(a, [(740, -40), (1320, -40), (1320, 760), (540, 760)], '#1238d6')
        halftone(a, 0, 0, 560, 720, 26, '#ff7a4a', 0)
        halftone(a, 760, 0, 520, 720, 26, '#3a62ff', 180)
    d.art('Colors', back, 0)
    d.picture('stock-person-3', 70, 70, 430, 460, 26, (12, '#ffffff'), focus=(.42, .3))
    d.picture('stock-team-4', 780, 70, 430, 460, 26, (12, '#ffffff'), focus=(.8, .5))
    d.art('Lightning', lambda a: (bolt(a, 640, 330, 330, '#ffffff', '#ffffff', 26), bolt(a, 640, 330, 330, '#ffd400')), 0)
    d.ink('VS', SPEED, 190, '#14141c', 628, 330, v='middle')
    d.rect(60, 570, 450, 104, '#14141c', 'Bar', 14)
    d.rect(770, 570, 450, 104, '#14141c', 'Bar', 14)
    d.ink('THE OLD ONE', SPEED, 70, '#ffffff', 285, 622, v='middle', maxw=410)
    d.ink('THE NEW ONE', SPEED, 70, '#ffffff', 995, 622, v='middle', maxw=410)
    d.save('thumbnail', 'versus')


@design
def top_ten():
    d = Board(THUMB, '#ffd400')
    black = '#16161a'
    d.art('Dots', lambda a: halftone(a, 0, 0, 1280, 420, 30, '#ffb700', 90), 0)
    d.picture('card-waterfall-01', 700, 90, 510, 540, 0, (14, black))
    d.art('Tape', lambda a: (box(a, -40, 640, 1360, 120, black), hazard(a, -40, 652, 1360, 40, '#ffd400', 34)), 0)
    d.ink('TOP', SPEED, 200, black, 56, 60, 'left', tall=150)
    d.ink('10', SPEED, 400, black, 44, 236, 'left', tall=330)
    d.rect(580, 440, 560, 110, '#e5232b', 'Bar')
    d.ink('HIDDEN PLACES', SPEED, 84, '#ffffff', 860, 496, v='middle', maxw=510)
    d.art('Arrow', lambda a: arrow(a, [(470, 150), (560, 110), (650, 180)], '#e5232b', 18, 66), 1.4)
    d.save('thumbnail', 'top-ten')


@design
def thirty_days():
    d = Board(THUMB, '#e5232b')
    d.art('Rays', lambda a: sunrays(a, 930, 360, 26, 0, 1300, '#f0463a'), 0)
    d.picture('stock-client-3', 690, 60, 520, 620, 'ellipse', (16, '#ffffff'), focus=(.45, .5))
    d.ink('I tried it for', BALOO, 74, '#ffffff', 60, 80, 'left')
    d.ink('30', BALOO, 300, '#ffe14d', 46, 170, 'left', tall=300)
    d.ink('days', BALOO, 150, '#ffffff', 60, 500, 'left')

    def signs(a):
        arrow(a, [(470, 600), (580, 640), (680, 560)], '#ffffff', 16, 62)
        for x, y, t in ((1190, 110, -40), (1226, 170, -15), (1130, 62, -65)):
            stroke(a, [polar(x, y, t, 0), polar(x, y, t, 56)], '#ffe14d', 14)
    d.art('Signs', signs, 1.4)
    d.save('thumbnail', 'thirty-days')


@design
def movie_review():
    d = Board(THUMB, '#1a0d12')

    def curtain(a):
        for i in range(17):
            x = i * 80 - 20
            box(a, x, -40, 80, 800, '#8f1622' if i % 2 else '#a81d2a')
            box(a, x + 52, -40, 28, 800, '#6f0f1a')
        for i in range(8):
            disc(a, 80 + i * 160, -10, 90, '#c42a35', ry=80)
        a.path('M-40 640H1320V760H-40Z', '#1a0d12')
        glow(a, 640, 640, 620, '#ffcf7a', .55, 260)
    d.art('Curtain', curtain, 0)
    d.art('Popcorn', lambda a: popcorn(a, 1070, 410, 250), 0, seed=8)
    d.art('Clapper', lambda a: clapper(a, 800, 560, 130, 10), 0)
    d.ink('Movie', SURF, 150, '#ffe9c4', 60, 80, 'left')
    d.ink('NIGHT', ANTON, 260, '#ffffff', 60, d.last[3] - 6, 'left', fit=600)
    d.art('Stars', lambda a: [a.path(star_path(98 + i * 92, 636, 42), '#ffc531' if i < 4 else '#6b4a3a') for i in range(5)], 0)
    d.save('thumbnail', 'movie-night')


@design
def lets_play():
    d = Board(THUMB, '#1b0b3b')

    def sunset(a):
        box(a, -40, -40, 1360, 480, gradient(a, ['#1b0b3b', '#6a1b7a', '#ff4f8b'], 90, (0, 0, 1280, 440)))
        a.path(ring_path(640, 380, 230), gradient(a, ['#ffe14d', '#ff7a3d', '#ff2e88'], 90, (410, 150, 460, 460)))
        for i, y in enumerate((300, 336, 374, 410)):
            box(a, 400, y, 480, 8 + i * 5, '#c93b86')
        for x, y, r in ((130, 90, 14), (330, 60, 9), (1010, 80, 12), (1180, 170, 9), (220, 220, 8), (930, 200, 7)):
            twinkle(a, x, y, r * 1.8, '#ffffff')
        peaks(a, [(110, 270, 230), (330, 330, 150), (1170, 260, 240), (960, 330, 150)], 442, '#3a1666', None, '#2a0f52')
        box(a, -40, 440, 1360, 330, '#170834')
        d = ''.join('M%.1f 440L%.1f 760' % (640 + i * 46, 640 + i * 300) for i in range(-15, 16))
        d += ''.join('M-40 %.1fH1320' % (440 + 330 * (i / 9) ** 2.1) for i in range(10))
        a.path(d, 'none', '#35e0ff', 3.5)
    d.art('Sunset', sunset, 0)
    d.ink('LET’S', ARCADE, 130, '#ffffff', 640, 90)
    d.ink('PLAY', ARCADE, 300, '#ffffff', 640, 226, fit=880, shadow=(10, 12, '#ff2e88'))
    d.rect(420, 596, 440, 80, '#ffe14d', 'Bar', 40)
    d.ink('EPISODE 1', ARCADE, 44, '#1b0b3b', 640, 636, v='middle')
    d.save('thumbnail', 'lets-play')


@design
def taste_test():
    d = Board(THUMB, '#ff8a1f')

    def back(a):
        a.path(petal_path(920, 370, 14, 460, .06), '#ffb52e')
        dots(a, 40, 580, 9, 5, 26, 5, '#ffd98a')
    d.art('Splash', back, 0)
    d.place('clams', 640, 70, 580, shadow=(10, 24, '#6a2a00', 26, .4))
    d.ink('IS THIS THE', BALOO, 76, '#5a1d0c', 60, 76, 'left')
    d.ink('BEST', BALOO, 160, '#ffffff', 56, d.last[3] + 26, 'left', fit=560)
    d.ink('PASTA', BALOO, 160, '#ffffff', 56, d.last[3] + 22, 'left', fit=560)
    d.ink('in town?', SURF, 100, '#5a1d0c', 60, d.last[3] + 34, 'left')
    d.art('Price', lambda a: a.path(burst_path(1150, 130, 14, 88, 112), '#d8262c'), 0)
    d.ink('9 €', BALOO, 74, '#ffffff', 1150, 130, v='middle', turn=8)
    d.save('thumbnail', 'taste-test')


@design
def podcast_talk():
    d = Board(THUMB, '#f3e9da')
    green, red = '#16423c', '#f0563a'

    def back(a):
        a.path(ring_path(1010, 370, 430), green)
        arcs(a, 1010, 370, 470, 44, 6, '#e2d3bb', 5)
    d.art('Circle', back, 0)
    d.picture('stock-story-podcast', 790, 150, 440, 440, 'ellipse', focus=(.3, .5))
    d.art('Microphone', lambda a: microphone(a, 720, 470, 220, '#d9dde2', red, '#14201e'), 0)
    d.ink('EPISODE 24', SPACE, 34, red, 64, 84, 'left', letters=.12)
    d.ink('How to\nstart\nagain', SOFT, 150, green, 60, 148, 'left', spacing=-.34, letters=-.03)
    d.art('Sound', lambda a: wave_bars(a, 60, 640, 420, 64, 34, '#b9c4b0', red, .45), 0)
    d.save('thumbnail', 'podcast-talk')


@design
def travel_diary():
    d = Board(THUMB, '#bfe0e6')
    ink = '#1f3a4a'

    def back(a):
        torn(a, -60, 470, 1400, 330, '#fff6e6', '#ffffff', 10, 't')
        stroke(a, [(80, 420), (250, 330), (420, 420), (330, 500), (260, 410), (480, 300), (620, 180)], '#ffffff', 7, dash='4 20')
        poly(a, [(600, 200), (728, 96), (662, 250), (640, 212)], '#ffffff')
        poly(a, [(640, 212), (728, 96), (628, 240)], '#a9c9d2')
    d.art('Paper plane', back, 0)
    d.polaroid('paradise', 760, 70, 400, 420, 22, 84)
    d.art('Tape', lambda a: tape(a, 960, 50, 190, 50, '#f0c23f', -5), 0)
    d.ink('one week in', HAND, 92, ink, 66, 70, 'left')
    d.ink('Greece', SURF, 210, '#e5513a', 60, 190, 'left', maxw=640)
    d.ink('for 300 €, with everything', SPACE, 44, ink, 66, 580, 'left')
    d.save('thumbnail', 'travel-diary')


@design
def how_to_fix():
    d = Board(THUMB, '#14213d')
    d.art('Paper', lambda a: grid(a, -40, -40, 1360, 800, 48, '#1e2f55', 3), 0)

    def tools(a):
        def wrench():
            a.path('M-34 -190A80 80 0 0 0 -30 -66L-30 190A30 30 0 0 0 30 190L30 -66A80 80 0 0 0 34 -190L34 -120L0 -98L-34 -120Z', '#c9d2e0')
            a.path('M-30 -60V190A30 30 0 0 0 0 220V-40Z', '#aab6c9')
            disc(a, 0, 184, 13, '#14213d')

        def driver():
            box(a, -9, -230, 18, 230, '#c9d2e0')
            poly(a, [(-9, -230), (9, -230), (4, -262), (-4, -262)], '#aab6c9')
            box(a, -34, -10, 68, 210, '#fca311', 26)
            for i in (-14, 6):
                box(a, i, 14, 8, 160, '#d88500', 4)
        at(a, 960, 350, wrench, 1.32, 42)
        at(a, 960, 350, driver, 1.28, -42)
    d.art('Tools', tools, 0)
    d.ink('FIX IT', ANTON, 240, '#ffffff', 60, 90, 'left', fit=590)
    d.rect(60, d.last[3] + 26, 590, 116, '#fca311', 'Bar')
    d.ink('IN 5 MINUTES', ANTON, 90, '#14213d', 355, d.last[3] + 84, v='middle', maxw=540)
    d.ink('No tools? No problem.', SPACE, 44, '#ffffff', 62, 600, 'left')
    d.save('thumbnail', 'fix-it')


# ---- posts, 4:5 ----

@design
def window_quote():
    d = Board(POST, '#e2c9a6')

    def sun(a):
        for x, y, w, h in ((-40, 60, 250, 420), (260, 60, 250, 420), (-40, 530, 250, 420), (260, 530, 250, 420)):
            poly(a, [(x, y - 40), (x + w, y + 60), (x + w + 330, y + h + 260), (x + 330, y + h + 160)], '#f3e0c3')

        def plant():
            a.line([(1060, 1420), (900, 1100), (780, 760)], 26, 8, '#d2b48b')
            for i, (x, y, t, s) in enumerate(((1010, 1310, 170, 330), (960, 1200, -20, 280), (900, 1080, 190, 330), (870, 1010, -35, 290), (820, 890, 200, 280), (800, 830, -48, 250), (780, 770, -110, 230))):
                a.leaf(x, y, t, s, '#d2b48b', .34, .1, half=False, vein='#d2b48b')
        plant()
    d.art('Light from a window', sun, 0, seed=2)
    ink = '#4a3520'
    d.ink('Some days\nbegin with\nsitting in\nthe sun.', EDIT, 134, ink, 96, 150, 'left', spacing=-.16, letters=-.01)
    d.art('Line', lambda a: loops(a, 104, 800, 230, 20, 4, ink, 5), 1.0)
    d.ink('@yourname', SANS, 34, ink, 98, 1230, 'left', letters=.06)
    d.save('instagram-post', 'morning-light')


@design
def big_sale():
    d = Board(POST, '#d9dedb')
    ink = '#2e1a1d'
    d.ink('SALE', ANTON, 600, ink, 540, 80, fit=960)
    d.picture('stock-client-2', 400, 330, 600, 900, 'arch', (14, '#d9dedb'), focus=(.44, .5))
    d.ink('new', SURF, 150, '#c2452d', 80, 610, 'left')
    d.ink('season', SURF, 150, '#c2452d', 60, 770, 'left', maxw=330)
    d.ink('-50%', ANTON, 140, ink, 76, 980, 'left', maxw=300)
    d.ink('in the shop\nand online', SANS, 38, ink, 80, 1144, 'left')
    d.ink('YOURSHOP.COM', SANS, 30, ink, 80, 1276, 'left', letters=.16)
    d.save('instagram-post', 'big-sale')


@design
def daily_coffee():
    d = Board(POST, '#f3eadb')
    green = '#2f6b52'
    d.frame(wavy(60, 60, 960, 1230, 12, 62), green, 7)

    def cup(a):
        w = 13
        a.line([(300, 640), (310, 800), (400, 900), (540, 920), (680, 900), (770, 800), (780, 640)], w, w, green)
        a.path(ring_path(540, 640, 240, 44), 'none', green, w)
        a.path(ring_path(540, 646, 196, 27), green)
        a.line([(778, 690), (880, 680), (890, 780), (740, 830)], w, w, green)
        a.line([(210, 930), (380, 985), (540, 992), (700, 985), (870, 930)], w, w, green)
        for x in (430, 540, 650):
            a.line([(x, 560), (x - 28, 500), (x + 24, 440), (x - 8, 376)], w, 8, green)
        for x, y in ((420, 760), (520, 820), (620, 750), (690, 800), (470, 860), (590, 870)):
            disc(a, x, y, 11, green)
    d.art('Cup', cup, 2.4, seed=4)
    d.art('Sparkles', lambda a: [twinkle(a, x, y, r, green) for x, y, r in ((190, 460, 44), (900, 520, 52), (250, 560, 24), (850, 410, 26))], 0)
    d.ink('Coffee, daily', SURF, 142, green, 540, 1010, maxw=820)
    d.ink('CAKE, SOMETIMES', SANS, 40, green, 540, 1200, letters=.24)
    d.ink('YOUR CAFÉ', SANS, 34, green, 540, 130, letters=.3)
    d.ink('SINCE THIS MORNING', SANS, 26, green, 540, 190, letters=.22)
    d.save('instagram-post', 'daily-coffee')


@design
def listen_now():
    d = Board(POST, '#ffb8a1')
    ink, red = '#2a1330', '#f03e2f'
    d.art('Circles', lambda a: arcs(a, 540, 560, 330, 58, 8, ['#ffa68a', '#ff987a'], 26), 0)
    d.picture('stock-author-2', 240, 260, 600, 600, 'ellipse', focus=(.72, .5))
    d.ink('NEW EPISODE', SPACE, 38, ink, 540, 90, letters=.2)
    d.ink('Say it out loud', GROT, 120, ink, 540, 920, maxw=940, letters=-.03)
    d.ink('with Mia Pop, who talks for a living', GROT_TEXT, 42, ink, 540, 1056)
    d.art('Player', lambda a: (box(a, 90, 1140, 900, 130, ink, 65), disc(a, 158, 1205, 46, red), icon(a, 'play', 158, 1205, 18, '#ffffff'),
                               wave_bars(a, 232, 1205, 560, 70, 44, '#6b5072', '#ffb8a1', .35)), 0)
    d.ink('24:10', SPACE, 36, '#ffffff', 940, 1205, 'right', 'middle')
    d.save('instagram-post', 'new-episode')


@design
def just_listed():
    d = Board(POST, '#17342f')
    cream, gold = '#f6efe0', '#e3b565'
    d.picture('stock-living-room', 60, 60, 960, 760, 'rect', focus=(.5, .6))
    d.rect(60, 740, 480, 160, '#17342f', 'Panel')
    d.ink('Just', PLAY_IT, 130, gold, 90, 770, 'left')
    d.ink('listed', PLAY, 170, cream, 60, 890, 'left')
    d.ink('Big windows, old floor, new coffee machine', SANS, 40, cream, 66, 1066, 'left')
    d.art('Signs', lambda a: [icon(a, k, x, 1190, 30, gold, '#17342f') for k, x in (('bed', 96), ('bath', 310), ('area', 524), ('car', 760))], 0)
    for x, text in ((144, '4 rooms'), (358, '2 baths'), (572, '180 m²'), (808, 'Garage')):
        d.ink(text, SANS, 32, cream, x, 1190, 'left', 'middle')
    d.ink('240 000 €', PLAY, 76, gold, 1016, 900, 'right')
    d.rule(540, 1250, 956, gold, 2)
    d.ink('0700 000 000 · youragency.com', SANS, 30, cream, 540, 1278, letters=.1)
    d.save('instagram-post', 'just-listed')


@design
def color_cloud():
    d = Board(POST, '#ff7a3d')

    def clouds(a):
        glow(a, 180, 200, 760, '#ff3d8b', 1)
        glow(a, 980, 420, 760, '#ffd23f', .95)
        glow(a, 260, 1140, 820, '#7a3dff', 1)
        glow(a, 980, 1240, 560, '#ff3d8b', .9)
    d.art('Colors', clouds, 0)
    d.ink('Rest is\npart of\nthe work.', GROT, 220, '#ffffff', 70, 330, 'left', spacing=-.24, letters=-.04)
    d.ink('NOTE TO SELF', SPACE, 34, '#ffffff', 76, 90, 'left', letters=.16)
    d.ink('01', SPACE, 34, '#ffffff', 1004, 90, 'right')
    d.rule(540, 1210, 928, '#ffffff', 3)
    d.ink('@yourname', SPACE, 36, '#ffffff', 76, 1240, 'left')
    d.art('Star', lambda a: twinkle(a, 966, 1262, 40, '#ffffff'), 0)
    d.save('instagram-post', 'rest-is-work')


@design
def we_are_open():
    d = Board(POST, '#fbe7c6')
    blue, red = '#1f4aa8', '#ef5a3c'

    def shop(a):
        box(a, 110, 700, 860, 560, '#fff8ea')
        box(a, 110, 1200, 860, 60, blue)
        n = 9
        for i in range(n):
            c = red if i % 2 == 0 else '#ffffff'
            w = 940 / n
            a.path('M%.1f 660h%.1fv130a%.1f %.1f 0 0 1 -%.1f 0Z' % (70 + i * w, w, w / 2, w / 2, w), c)
        box(a, 70, 640, 940, 34, blue)
        box(a, 170, 900, 400, 250, '#bfe0e6')
        poly(a, [(170, 1010), (300, 900), (380, 900), (170, 1080)], '#ffffff', opacity=.5)
        box(a, 170, 900, 400, 250, 'none', 0, blue, 14)
        for i, c in enumerate((red, '#f0c23f', '#2f6b52')):
            x = 240 + i * 128
            poly(a, [(x - 30, 1090), (x + 30, 1090), (x + 22, 1146), (x - 22, 1146)], c)
            for t in (-130, -90, -50):
                a.leaf(x, 1092, t, 92, '#4d8a57', .4)
        box(a, 660, 880, 230, 320, blue)
        box(a, 690, 910, 170, 180, '#bfe0e6')
        disc(a, 700, 1130, 12, '#f0c23f')
        box(a, 716, 960, 118, 56, '#ffffff', 8, turn=-4)
        box(a, -40, 1260, 1160, 130, '#e7c48d')
    d.art('Shop', shop, 0, seed=6)
    d.ink('OPEN', ANTON, 40, red, 775, 988, v='middle', turn=-4)
    d.ink('We are', GROT, 230, blue, 60, 80, 'left', letters=-.04)
    d.ink('open!', GROT, 330, red, 60, d.last[3] + 26, 'left', letters=-.04)
    d.ink('Come in,\nwe have\ncookies.', HAND, 68, blue, 1010, 330, 'right', spacing=-.1)
    d.save('instagram-post', 'we-are-open')


@design
def desk_notes():
    d = Board(POST, '#f4f1ea')
    ink = '#2b2f3a'
    d.art('Squared paper', lambda a: grid(a, -40, -40, 1160, 1430, 45, '#d9e2ea', 2), 0)
    d.ink('3 things', SOFT, 190, ink, 540, 84, letters=-.03)
    d.art('Marker', lambda a: a.line([(262, 372), (540, 360), (824, 370)], 74, 66, '#ffe36e', opacity=.95), 2.0)
    d.ink('I learned this year', HAND, 92, ink, 540, 318)
    colors = ('#ffd0c4', '#ffe36e', '#bfe3d3')
    texts = ('Ask for help\nbefore the\nlast minute.', 'Half done\nis still\nhalf done.', 'Nobody saw\nthe mistake\nbut me.')
    spots = ((300, 690, -4), (770, 760, 4), (380, 1100, 3))

    def notes(a):
        for (x, y, t), c in zip(spots, colors):
            note(a, x, y, 400, 350, c, t)
        tape(a, 300, 520, 150, 44, '#8fb9c4', -8)
        pushpin(a, 780, 612, 20, '#ef5a3c')
        clip_(a, 250, 940, 150, '#5b6b8c', -4)
        arrow(a, [(700, 1190), (800, 1250), (900, 1170)], ink, 8, 40)
    d.art('Notes', notes, 0)
    for (x, y, t), text in zip(spots, texts):
        d.ink(text, HAND, 68, ink, x, y, v='middle', spacing=-.08)
    d.ink('and yours?', HAND, 70, ink, 860, 1050, turn=-4)
    d.save('instagram-post', 'desk-notes')


@design
def win_this():
    d = Board(POST, '#6b3df5')
    yellow, pink = '#ffe14d', '#ff9ad5'
    d.art('Rays', lambda a: sunrays(a, 540, 840, 22, 0, 1300, '#7a50f8'), 0)
    d.art('Confetti', lambda a: confetti(a, (yellow, pink, '#ffffff', '#4ee0c1'), 60, 0, 0, 1080, 1350, 30, (120, 60, 840, 1120)), 0, seed=11)
    d.art('Gift', lambda a: gift(a, 540, 1130, 520, 420, pink, yellow), 0)
    d.ink('Win this', PUFF, 190, '#ffffff', 540, 90, maxw=920)
    d.ink('for you and a friend', PUFF, 68, yellow, 540, 290)
    d.rect(130, 1180, 820, 116, '#ffffff', 'Bar', 58)
    d.ink('Like, follow and tag one person', GROT, 42, '#4a21c9', 540, 1238, v='middle', maxw=720)
    d.save('instagram-post', 'win-this')


@design
def leg_day():
    d = Board(POST, '#101114')
    lime = '#d4ff3a'

    def bar(a):
        box(a, -40, 862, 1160, 26, '#c3c8d0')
        for side in (-1, 1):
            for x, h, c in ((300, 300, '#2b2f38'), (362, 240, lime), (416, 170, '#2b2f38')):
                box(a, 540 + side * x - 27, 875 - h / 2, 54, h, c, 14)
                box(a, 540 + side * x - 27, 875 - h / 2, 14, h, light(c, .16), 7)
            box(a, 540 + side * 256 - 14, 836, 28, 78, '#8b919c', 6)
        for i in range(9):
            box(a, 420 + i * 28, 862, 10, 26, '#8b919c')
    d.ink('NO', GOTHIC, 300, '#23262d', 540, 50, fit=1000)
    d.art('Weights', bar, 0)
    d.ink('EXCUSES', GOTHIC, 300, '#ffffff', 540, 330, fit=940)
    d.ink('30 minutes, 3 times a week, for free', GROT_TEXT, 44, '#ffffff', 540, 1074)
    d.rect(300, 1160, 480, 110, lime, 'Button', 55)
    d.ink('START TODAY', GOTHIC, 70, '#101114', 540, 1215, v='middle', letters=.03)
    d.save('instagram-post', 'no-excuses')


@design
def happy_birthday_post():
    d = Board(POST, '#ffdf6b')

    def party(a):
        for x, y, s, c in ((150, 420, 120, '#ff5c5c'), (320, 250, 100, '#5fb7ff'), (930, 380, 126, '#7a5cff'), (770, 230, 96, '#ff8ac2'), (60, 180, 80, '#39c98a'), (1030, 150, 84, '#ff8a3c')):
            balloon(a, x, y, s, c, '#5a4a2a', 4)
        tiered_cake(a, 540, 1280, 420, ('#ff8ac2', '#fff6ec', '#5fb7ff'), '#ffffff', '#ff5c5c')
        confetti(a, ('#ff5c5c', '#5fb7ff', '#7a5cff', '#ffffff', '#39c98a'), 36, 0, 850, 1080, 480, 26, (220, 750, 640, 600))
    d.art('Party', party, 0, seed=7)
    d.ink('Happy', PUFF, 180, '#3a2350', 540, 390)
    d.ink('birthday!', PUFF, 200, '#3a2350', 540, 540, maxw=900)
    d.save('instagram-post', 'happy-birthday')


# ---- stories, 9:16 ----

@design
def scrapbook():
    d = Board(STORY_PAGE, '#c9a27a')

    def paper(a):
        torn(a, 60, 130, 960, 1640, '#fbf3e2', '#ffffff', 12, 'tblr')
        for i in range(34):
            stroke(a, [(110, 260 + i * 44), (970, 260 + i * 44)], '#eadfc8', 2)
        torn(a, -50, 1650, 560, 400, '#7f9a86', '#f7f2e6', 11, 'tr')
        torn(a, 700, -60, 440, 330, '#e8b04a', '#fff8ea', 11, 'bl')
    d.art('Papers', paper, 0, seed=12)
    d.polaroid('card-goldfield-02', 190, 380, 640, 700, 34, 150)

    def flowers(a):
        a.sprig([(900, 1500), (930, 1260), (860, 1050)], '#6f8560', 110, 11, .3, 44, thick=7)
        a.stem(860, 1520, 800, 1230, .08, '#6f8560', 8, 6)
        a.cosmos(800, 1210, 120, '#d9729a')
        a.stem(900, 1520, 960, 1340, -.06, '#6f8560', 8, 6)
        a.daisy(965, 1320, 86)
        tape(a, 880, 1470, 190, 52, '#e8d9b8', -14)
        tape(a, 230, 350, 220, 58, '#8fb9c4', -34)
    d.art('Flowers', flowers, 0, seed=4)
    d.ink('a very\ngood day', HAND, 170, '#4a3524', 150, 1290, 'left', spacing=-.22)
    d.ink('sunday, the 12th', HAND, 60, '#4a3524', 510, 1116)
    d.ink('KEEP THIS', SPACE, 36, '#4a3524', 880, 90, turn=-7)
    d.save('story', 'scrapbook')


@design
def month_in_photos():
    d = Board(STORY_PAGE, '#f1ede6')
    ink = '#2c2a28'
    d.ink('December', PLAY_IT, 170, ink, 540, 130, maxw=900)
    d.ink('IN NINE PHOTOS', SANS, 40, ink, 540, 330, letters=.34)
    names = ('lake', 'card-kitten-01', 'card-coffee-03', 'skyline', 'balloon-photo', 'card-fruit-09', 'paradise', 'stock-tart', 'card-sunset-01')
    for i, name in enumerate(names):
        d.picture(name, 60 + (i % 3) * 324, 450 + (i // 3) * 404, 312, 392, 24, seed=i)
    d.art('Hearts', lambda a: (a.path(heart_path(1000, 1640, 34), '#e5513a'),), 0)
    d.ink('which one is your favorite?', HAND, 76, ink, 500, 1730)
    d.save('story', 'month-in-photos')


@design
def birthday_story():
    d = Board(STORY_PAGE, '#ff9fc2')
    red, cream = '#e0304a', '#fff6e8'

    def back(a):
        stripes(a, -30, -40, 1140, 2000, 10, '#ffb3cf')
        bunting(a, -20, 40, 1100, 40, 130, 11, (red, cream, '#ffd23f', '#5fb7ff'), red, 96, 6)
    d.art('Stripes', back, 0)
    d.ink('Happy birthday,', SURF, 190, red, 540, 330, maxw=940)
    d.ink('Bruno!', SURF, 230, red, 540, 540)
    d.art('Paper 1', lambda a: at(a, 340, 1280, lambda: (shade(a, -250, -300, 500, 620), box(a, -250, -300, 500, 620, cream)), 1, 0), 0)
    d.picture('card-puppy-02', 122, 1012, 436, 470, focus=(.5, .3))
    d.art('Paper 2', lambda a: (shade(a, 540, 1130, 460, 580), box(a, 540, 1130, 460, 580, cream)), 0)
    d.picture('shop-dog', 572, 1162, 396, 430, focus=(.6, .5))
    d.ink('at three months', HAND, 66, red, 340, 1512, maxw=420)
    d.ink('now', HAND, 80, red, 770, 1618)
    d.art('Signs', lambda a: (party_hat(a, 338, 1052, 150, '#5fb7ff', cream, '#ffd23f', -6), tape(a, 770, 1126, 190, 54, '#ffd23f', 5),
                              [twinkle(a, x, y, r, cream) for x, y, r in ((930, 960, 60), (1000, 1040, 34), (90, 1700, 50))]), 0)
    d.ink('Same eyes. Many more slippers.', GROT_TEXT, 46, red, 540, 1800)
    d.save('story', 'birthday-story')


@design
def new_post():
    d = Board(STORY_PAGE, '#c8f04b')
    ink = '#17181c'

    def signs(a):
        for x, y, s, n, c in ((70, 500, 150, 8, '#ff7bd1'), (1000, 440, 140, 6, '#5a8bff'), (90, 1560, 170, 7, '#ff8a3c'), (1000, 1810, 170, 9, '#ff7bd1')):
            a.path(petal_path(x, y, n, s, .2), c, ink, 7)
            disc(a, x, y, s * .26, '#ffffff', ink, 7)
    d.art('Flowers', signs, 0)
    d.ink('new post!', GROT, 220, ink, 540, 140, maxw=800, letters=-.04)
    d.art('Window', lambda a: (box(a, 170, 490, 780, 1010, ink, 36), box(a, 150, 470, 780, 1010, '#ffffff', 36, ink, 8),
                               stroke(a, [(150, 560), (930, 560)], ink, 8), [disc(a, 200 + i * 48, 516, 15, c, ink, 5) for i, c in enumerate(('#ff5c5c', '#ffd23f', '#39c98a'))]), 0)
    d.picture('stock-frame-plant', 200, 610, 680, 680, 20, focus=(.75, .5))
    d.ink('Five plants I could not kill', GROT, 46, ink, 540, 1340, maxw=660)
    d.ink('and I really tried', GROT_TEXT, 40, ink, 540, 1410)
    d.rect(290, 1580, 500, 120, ink, 'Button', 60)
    d.ink('TAP TO READ', GROT, 48, '#c8f04b', 540, 1640, v='middle')
    d.save('story', 'new-post')


@design
def ask_me():
    d = Board(STORY_PAGE, '#24135f')

    def back(a):
        glow(a, 200, 300, 900, '#7a3dff', .9)
        glow(a, 950, 1600, 900, '#ff4f8b', .75)
        for x, y, r in ((120, 720, 30), (960, 300, 40), (1000, 380, 20), (90, 1380, 34), (980, 1180, 26)):
            twinkle(a, x, y, r, '#ffffff')
    d.art('Lights', back, 0)
    d.ink('Ask me', GROOVY, 230, '#ffffff', 540, 220, maxw=900)
    d.ink('anything', GROOVY, 230, '#ffe14d', 540, 440, maxw=900)
    rows = (('left', 'Do you ever sleep?', '#ffffff', '#24135f'), ('right', 'On Tuesdays, yes', '#ffe14d', '#24135f'), ('left', 'Cats or dogs?', '#ffffff', '#24135f'),
            ('right', 'Next question', '#ffe14d', '#24135f'))
    y = 790
    for side, text, back_, ink in rows:
        w = 640
        x = 80 if side == 'left' else 360
        d.art('Bubble', lambda a: (box(a, x, y, w, 150, back_, 75), poly(a, [(x + 60, y + 120), (x + 150, y + 140), (x + 34, y + 196)] if side == 'left' else
                                                                        [(x + w - 60, y + 120), (x + w - 150, y + 140), (x + w - 34, y + 196)], back_)), 0)
        d.ink(text, GROT, 54, ink, x + w / 2, y + 75, v='middle', maxw=w - 100)
        y += 220
    d.save('story', 'ask-me-anything')


@design
def weekend_sale_story():
    d = Board(STORY_PAGE, '#f6e7d4')
    red = '#d43a26'
    d.art('Checks', lambda a: (checker(a, 0, 0, 12, 2, 90, red), checker(a, 0, 1740, 12, 2, 90, red)), 0)
    for i in range(3):
        d.ink('SALE', ANTON, 400, red if i == 0 else '#f0c9ae', 540, 250 + i * 390, fit=940)
    d.picture('stock-client-4', 280, 640, 520, 700, 'ellipse', (16, '#f6e7d4'), focus=(.5, .1))
    d.rect(210, 1260, 660, 130, '#22201e', 'Bar', 65)
    d.ink('THIS WEEKEND ONLY', ANTON, 62, '#f6e7d4', 540, 1325, v='middle', letters=.03)
    d.ink('Up to 60% off, until Sunday at eight', GROT_TEXT, 46, '#22201e', 540, 1520)
    d.ink('yourshop.com', GROT, 60, red, 540, 1610)
    d.save('story', 'weekend-sale')
