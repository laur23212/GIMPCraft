# For channels and profiles: banners, pins, a page for a link in bio, screens of a stream, backgrounds of calls
# and computers, posts, stories and thumbnails. make-more-templates.py reads this file, it does not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
rules:   what has to be seen of a YouTube banner is in its middle, 1546 x 423 pixels. Phones show only that
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | covers, tickets, banners and more | created
"""

YOUTUBE, FACEBOOK, LINKEDIN = (2560, 1440), (1640, 924), (1584, 396)
PIN, WIDE = (1000, 1500), (1920, 1080)


# ---- banners ----

@design
def youtube_travel():
    d = Board(YOUTUBE, '#0d1a2b')
    w, h = YOUTUBE
    yellow = '#ffd23f'
    d.full('look-up-1', (.5, .88))
    d.art('Light', lambda a: glow(a, w / 2, h / 2, 1200, '#0a1424', .75, 420), 0)
    d.ink('FAR', ANTON, 400, '#ffffff', 540, 560, 'left', tall=250)
    far = d.last
    d.ink('enough', SURF, 205, yellow, far[2] + 50, 590, 'left')
    d.ink('New trip every Thursday. I forget something every time.', GROT, 44, '#ffffff', 544, 880, 'left', maxw=1050)
    d.picture('thirty-days-1', 1700, 555, 330, 330, 'ellipse', (14, yellow), focus=(.5, .25))
    d.save('banner', 'youtube-travel')


@design
def youtube_kitchen():
    d = Board(YOUTUBE, '#ff6a3d')
    w, h = YOUTUBE
    cream, ink = '#fff4df', '#3a1610'

    def cloth(a):
        for i in range(0, 27, 2):
            box(a, i * 100, 0, 100, h, '#ff7d52')
        for y in (0, h - 300):
            checker(a, 0, y, 26, 3, 100, cream)
        box(a, 0, 300, w, 16, ink)
        box(a, 0, h - 316, w, 16, ink)
    d.art('Cloth', cloth, 0)
    d.place('pasta-thursday-1', 300, 330, 780, shadow=(10, 24, '#5a1808', 30, .4))
    d.ink('One pan', SOFT, 300, cream, 1130, 520, 'left', fit=900)
    d.ink('and a spoon', SURF, 150, ink, 1140, 730, 'left')
    d.ink('DINNER IN 20 MINUTES, DISHES IN 5', SAIRA, 58, cream, 1142, 930, 'left', maxw=900)
    d.save('banner', 'youtube-kitchen')


@design
def youtube_gaming():
    d = Board(YOUTUBE, '#1a1033')
    w, h = YOUTUBE

    def sky(a):
        s = 40
        box(a, 0, 0, w, h, gradient(a, ['#140a30', '#3a1a6b', '#a5338a', '#ff7a5c']))
        r = a.r
        for i in range(90):
            x, y = int(r.uniform(0, 64)) * s, int(r.uniform(0, 18)) * s
            box(a, x + 12, y + 12, 14, 14, '#ffffff', opacity=r.choice((.4, .7, 1)))
        # a sun of steps
        for j, half in enumerate((3, 5, 6, 7, 8, 8, 8, 8)):
            if j not in (5, 7):
                box(a, w / 2 - half * s, 740 + j * s, 2 * half * s, s + .5, '#ffd35c')
        # hills of blocks
        for c, base, high, f in (('#5b1f78', 25, 5, .42), ('#3a1459', 29, 4, .27), ('#1d0b38', 32, 3, .36)):
            for i in range(65):
                t = base - round((math.sin(i * f) + math.sin(i * f * 2.3 + 1)) * high / 2)
                box(a, i * s, t * s, s + .5, h - t * s, c)
    d.art('World', sky, 0, seed=3)
    d.dress(d.ink('YOUR NAME', ARCADE, 200, '#ffb547', w / 2, 570, maxw=1400), 'PIXEL')
    d.rect(w / 2 - 560, 770, 1120, 186, '#1d0b38', 'Band', 0)
    d.ink('PLAYS BADLY, LAUGHS A LOT', ARCADE, 58, '#ffffff', w / 2, 800, maxw=1040)
    d.ink('live on Fridays at 8', SPACE, 48, '#ffe08a', w / 2, 885)
    d.save('banner', 'youtube-gaming')


@design
def facebook_market():
    d = Board(FACEBOOK, '#f6ecd4')
    w, h = FACEBOOK
    green, red = '#2d5a3d', '#d8432f'

    def stall(a):
        box(a, 0, 690, w, 240, '#c99a62')
        for i in range(7):
            a.path('M%d 690V930' % (i * 274), 'none', '#b58549', 6)
        n = 14
        for i in range(n):
            x = i * w / n
            c = red if i % 2 == 0 else '#fff8ea'
            a.path('M%.1f 0h%.1fv130a%.1f %.1f 0 0 1 -%.1f 0Z' % (x, w / n + .4, w / n / 2, w / n / 2, w / n), c)
        # crates with fruit
        for k, (x, c) in enumerate(((930, '#e84a35'), (1180, '#f4b63a'), (1420, '#7fae4a'))):
            for i in range(9):
                disc(a, x + 24 + (i % 5) * 42 + (i // 5) * 20, 608 - (i // 5) * 36, 27, c if i % 2 else light(c, .1))
                a.leaf(x + 24 + (i % 5) * 42 + (i // 5) * 20, 585 - (i // 5) * 36, -60, 20, green, .5, half=False)
            box(a, x - 10, 620, 224, 110, '#a8733c', 6)
            box(a, x - 10, 650, 224, 10, '#8f5f2e')
            box(a, x - 10, 690, 224, 10, '#8f5f2e')
    d.art('Stall', stall, 0)
    d.ink('Saturday', SURF, 150, red, 90, 245, 'left')
    d.ink('MARKET', ANTON, 300, green, 90, 420, 'left', tall=210)
    d.ink('Bring a bag. Bring a bigger bag.', GROT, 42, '#ffffff', 90, 760, 'left')
    d.ink('8 to 1, behind the church', GROT, 42, '#ffffff', 90, 820, 'left')
    d.save('banner', 'facebook-market')


@design
def linkedin_banner():
    d = Board(LINKEDIN, '#e9e4da')
    w, h = LINKEDIN
    ink, orange = '#16181d', '#ff5a1f'
    d.picture('big-plan-1', 1130, 0, 454, h, focus=(.3, .3), gray=True)
    d.rect(1112, 0, 18, h, orange, 'Line')
    d.ink('I make complicated\nthings short.', GROT, 76, ink, 420, 96, 'left', spacing=-.12, letters=-.02)
    d.ink('Your Name, product designer', GROT_TEXT, 28, ink, 424, 292, 'left')
    d.save('banner', 'linkedin-short')


@design
def linkedin_studio():
    d = Board(LINKEDIN, '#14342f')
    w, h = LINKEDIN
    lime, cream = '#cdf564', '#f6f1e2'

    def shapes(a):
        s = h / 3
        for i in range(12):
            for j in range(3):
                x, y = w - (i % 6 + 1) * s, j * s
                if i >= 6:
                    continue
                k = (i * 2 + j * 5) % 6
                c = (lime, '#2b6b5f', '#ff8a5c', cream, '#2b6b5f', '#1f4d45')[k]
                if k in (0, 3):
                    disc(a, x + s / 2, y + s / 2, s / 2, c)
                elif k in (1, 2):
                    a.path('M%.1f %.1fh%.1fa%.1f %.1f 0 0 1 -%.1f %.1fZ' % (x, y, s, s, s, s, s), c)
                elif k == 4:
                    a.path('M%.1f %.1fv-%.1fa%.1f %.1f 0 0 1 %.1f %.1fZ' % (x, y + s, s, s, s, s, s), c)
                else:
                    box(a, x, y, s, s, c)
    d.art('Shapes', shapes, 0)
    d.ink('YOUR STUDIO', GROT, 92, cream, 330, 120, 'left', maxw=430, letters=-.02)
    d.ink('Brands for people who\nhate the word brand', GROT_TEXT, 30, lime, 334, 218, 'left', spacing=.02)
    d.save('banner', 'linkedin-studio')


@design
def email_header():
    d = Board((1200, 400), '#ffd9c7')
    ink, red = '#3b1a22', '#ef4a3a'

    def post(a):
        box(a, 820, 90, 300, 200, '#fff8f0', 10, turn=8)
        a.group(lambda: (poly(a, [(0, 0), (150, 112), (300, 0)], '#ffe9dc', ink, 0), a.path('M4 4L150 116L296 4', 'none', red, 7), a.path(heart_path(150, 120, 34), red)), 'translate(834 70) rotate(8)')
        for x, y, r in ((780, 90, 20), (1150, 320, 26), (760, 300, 14)):
            twinkle(a, x, y, r * 1.5, red)
        stroke(a, [(560, 330), (640, 340), (710, 300), (760, 250)], red, 5, dash='2 14')
    d.art('Letter', post, 0)
    d.ink('You have', EDIT, 84, ink, 70, 70, 'left')
    d.ink('nice mail', EDIT_IT, 170, red, 64, 150, 'left')
    d.ink('YOUR SHOP · MARCH LETTER', SANS, 24, ink, 72, 325, 'left', letters=.16)
    d.save('banner', 'email-header')


# ---- a stream ----

@design
def stream_starting():
    d = Board(WIDE, '#140f2e')
    w, h = WIDE

    def floor(a):
        box(a, 0, 0, w, h, gradient(a, ['#0c0822', '#2a1259', '#7c1f7a']))
        glow(a, w / 2, 700, 1000, '#ff3fa4', .55, 330)
        for i in range(-16, 17):
            a.path('M%.1f 700L%.1f 1090' % (w / 2 + i * 62, w / 2 + i * 260), 'none', '#ff6ad5', 3, .8)
        y, step = 700, 9
        while y < h:
            a.path('M0 %.1fH%d' % (y, w), 'none', '#ff6ad5', 3, .8)
            y += step
            step *= 1.42
        for i in range(60):
            disc(a, a.r.uniform(0, w), a.r.uniform(0, 560), a.r.uniform(1, 4), '#ffffff', opacity=.8)
    d.art('Floor', floor, 0, seed=5)
    d.dress(d.ink('Starting soon', BALOO, 230, '#ff6ad5', w / 2, 270, maxw=1500), 'STRIPES')
    d.ink('Get a snack. Get another snack.', SPACE, 54, '#ffffff', w / 2, 560)
    d.ink('@yourname', SPACE, 44, '#ffffff', w / 2, 980)
    d.save('banner', 'starting-soon')


@design
def stream_pause():
    d = Board(WIDE, '#ffd95a')
    w, h = WIDE
    ink = '#2b1b3d'

    def nap(a):
        for i in range(-4, 30):
            poly(a, [(i * 150, 0), (i * 150 + 75, 0), (i * 150 - 365, h), (i * 150 - 440, h)], '#ffe07a')
        a.shape([(1040, 900), (1100, 720), (1400, 640), (1720, 720), (1800, 900), (1640, 980), (1180, 980)], '#ff8a5c')
        a.shape([(1120, 860), (1180, 740), (1400, 690), (1660, 740), (1720, 860), (1400, 920)], '#ffb08a')
        cat(a, 1400, 700, 200, '#6b4a8a', ink)
        for i, (x, y, s) in enumerate(((1640, 470, 60), (1720, 360, 84), (1810, 210, 116))):
            stroke(a, [(x - s / 2, y - s / 2), (x + s / 2, y - s / 2), (x - s / 2, y + s / 2), (x + s / 2, y + s / 2)], ink, s * .2, soft=False)
    d.art('Nap', nap, 0)
    d.ink('Be right', SOFT, 260, ink, 110, 210, 'left')
    d.ink('back', SURF, 330, '#e8453c', 110, 480, 'left')
    d.ink('The cat is in charge now.', GROT, 52, ink, 116, 900, 'left')
    d.save('banner', 'be-right-back')


@design
def call_background():
    d = Board(WIDE, '#e9dfd0')
    w, h = WIDE

    def room(a):
        box(a, 0, 0, w, 860, '#d9e0d3')
        box(a, 0, 860, w, 240, '#c9a47a')
        box(a, 0, 846, w, 22, '#f6f1e6')
        # a window with a morning
        box(a, 110, 110, 470, 560, '#ffffff', 10)
        box(a, 134, 134, 422, 512, gradient(a, ['#bfe3f2', '#fbe6c8'], 90, (134, 134, 422, 512)))
        clipped(a, box_path(134, 134, 422, 512), lambda: (disc(a, 430, 330, 60, '#ffdf8a'), hills(a, 560, 50, '#8fb39a', 2, 700), hills(a, 600, 40, '#6f9a80', 3, 700, 1)))
        box(a, 336, 134, 18, 512, '#ffffff')
        box(a, 134, 380, 422, 18, '#ffffff')
        # shelves with books and plants
        for y in (300, 540):
            box(a, 1300, y, 520, 18, '#a8754a', 4)
        x = 1320
        for i, (ww, hh, c) in enumerate(((34, 130, '#d6604a'), (26, 112, '#2f6f73'), (40, 142, '#e8b04a'), (30, 120, '#f6f1e6'), (34, 134, '#3d4f8f'), (24, 104, '#c98a9a'))):
            box(a, x, 300 - hh, ww, hh, c, 3)
            x += ww + 3
        box(a, 1690, 230, 76, 70, '#d9805a', 8)
        for t in (-130, -105, -80, -55, -150, -30):
            a.leaf(1728, 232, t, 110, '#4f7f5c', .32, .1)
        box(a, 1330, 440, 130, 100, '#ffffff', 4, '#a8754a', 8)
        a.path(heart_path(1395, 490, 26), '#d6604a')
        x = 1560
        for ww, hh, c in ((30, 124, '#87a878'), (38, 140, '#7a3f6b'), (28, 110, '#e07a3f'), (34, 128, '#f6f1e6'), (30, 136, '#2f6f73')):
            box(a, x, 540 - hh, ww, hh, c, 3)
            x += ww + 3
        # a big plant and a lamp
        a.path('M150 860L180 1010H330L360 860Z', '#d9805a')
        for t, long in ((-90, 330), (-118, 300), (-62, 300), (-142, 230), (-38, 230)):
            a.leaf(255, 866, t, long, '#4f7f5c' if t % 4 else '#6b9a74', .3, .12, vein='#3f6a4b')
        a.path('M1100 0V150', 'none', '#33302c', 7)
        a.path('M1000 250a100 100 0 0 1 200 0Z', '#e8b04a')
        glow(a, 1100, 290, 260, '#ffe9ae', .5)
    d.art('Room', room, 0, seed=4)
    d.ink('YOUR NAME', SANS, 34, '#3f4a3f', 1560, 660, letters=.2)
    d.ink('probably on mute', EDIT_IT, 62, '#3f4a3f', 1560, 712)
    d.save('banner', 'video-call-room')


# ---- wallpapers ----

@design
def desktop_folders():
    d = Board((2560, 1440), '#efe3d3')
    w, h = 2560, 1440
    ink = '#3a2c28'

    def parts(a):
        for x, y, ww, hh, c in ((70, 80, 760, 620, '#f7efe3'), (70, 740, 760, 620, '#f3cdb8'), (870, 80, 760, 1280, '#dfe6d6'), (1670, 80, 820, 620, '#f6dfa8')):
            box(a, x, y, ww, hh, c, 44)
        a.sprig([(840, 1380), (780, 1250), (800, 1090)], '#9fae8c', 90, 7, .36, 46, thick=6)
    d.art('Parts', parts, 0)
    d.picture('small-reminder-1', 1670, 740, 820, 620, 44, focus=(.5, .5))
    for x, y, text in ((130, 130, 'To do'), (130, 790, 'Later'), (930, 130, 'Doing now'), (1730, 130, 'Screenshots, oh no')):
        d.ink(text, EDIT_IT, 84, ink, x, y, 'left')
    d.ink('Close some\ntabs.', SOFT, 130, '#1f3556', 2080, 1050, v='middle', spacing=-.1)
    d.save('banner', 'tidy-desktop')


@design
def phone_wallpaper():
    d = Board((1170, 2532), '#f26b3a')
    w, h = 1170, 2532

    def waves(a):
        box(a, 0, 0, w, h, gradient(a, ['#ffd36e', '#ff9a5a', '#f2547a']))
        disc(a, w / 2, 1210, 330, '#fff1c9')
        for i, c in enumerate(('#ff7f66', '#ef5a72', '#c9447c', '#8f3682', '#5a2a78', '#321d5c')):
            y = 1330 + i * 190
            pts = [(-60 + k * 180, y + math.sin(k * 1.1 + i * 1.7) * 64) for k in range(9)]
            a.path(smooth(pts) + 'V%dH-60Z' % (h + 60), c)
    d.art('Waves', waves, 0)
    d.ink('breathe', EDIT_IT, 250, '#ffffff', w / 2, 2120)
    d.ink('IN THROUGH THE NOSE, OUT OF THE GROUP CHAT', SANS, 27, '#ffffff', w / 2, 2370, letters=.1, maxw=1000)
    d.save('story', 'phone-breathe')


# ---- link in bio ----

def _links(d, x, y, w, rows, back, ink, font_name=GROT, high=132, gap=34, r=66, size=46, line=None):
    for text in rows:
        if line:
            d.art('Button', lambda a, y=y: box(a, x, y, w, high, back, r, line, 5), 0)
        else:
            d.rect(x, y, w, high, back, 'Button', r)
        d.ink(text, font_name, size, ink, x + w / 2, y + high / 2, v='middle', maxw=w - 80)
        y += high + gap
    return y


@design
def bio_sunny():
    d = Board(STORY_PAGE, '#ffe3b8')
    w, h = STORY_PAGE
    ink, red = '#3a1a14', '#f0502f'

    def sun(a):
        sunrays(a, w / 2, 430, 20, 0, 1500, '#ffd595', .5)
        a.path(petal_path(w / 2, 430, 12, 292, .12), red)
    d.art('Sun', sun, 0)
    d.picture('cv-green-1', w / 2 - 215, 215, 430, 430, 'ellipse')
    d.ink('Your Name', SURF, 130, red, w / 2, 790)
    d.ink('Ceramics, soup and small opinions', GROT_TEXT, 42, ink, w / 2, 985)
    _links(d, 110, 1100, w - 220, ('The shop is open', 'Learn to make a bowl', 'My soup, the recipe', 'Write me a letter'), '#fffaf0', ink)
    d.ink('@yourname', GROT, 38, red, w / 2, 1810)
    d.save('story', 'link-in-bio-sunny')


@design
def bio_night():
    d = Board(STORY_PAGE, '#0d0d12')
    w, h = STORY_PAGE
    lime = '#d4ff3a'
    d.picture('live-tonight-1', 0, 0, w, 1000, focus=(.5, .4), gray=True)
    d.art('Fade', lambda a: glow(a, w / 2, 1020, 900, '#0d0d12', 1, 330), 0)
    d.ink('YOUR NAME', ANTON, 300, lime, w / 2, 790, fit=w - 140)
    _links(d, 70, 1110, w - 140, ('Listen to the new one', 'Tickets for the tour', 'Shirts that fit', 'Call my manager, my mom'), '#0d0d12', '#ffffff', SPACE, 130, 30, 0, 44, lime)
    d.ink('NEW SONG OUT FRIDAY', SPACE, 34, lime, w / 2, 1810)
    d.save('story', 'link-in-bio-night')


# ---- pins ----

@design
def pin_recipe():
    d = Board(PIN, '#f7ead6')
    w, h = PIN
    red, ink = '#c9372c', '#2e1a12'
    d.picture('month-in-photos-8', 0, 0, w, 720, focus=(.5, .7))
    d.art('Paper', lambda a: torn(a, -30, 640, w + 60, 950, '#f7ead6', '#ffffff', 9, 't'), 0, seed=6)
    d.ink('The lemon pie', SOFT, 130, red, w / 2, 730, maxw=880)
    d.ink('that ended an argument', EDIT_IT, 84, ink, w / 2, 870, maxw=860)
    for i, (number, what) in enumerate((('6', 'lemons'), ('4', 'eggs'), ('50', 'minutes'), ('0', 'leftovers'))):
        x = 155 + i * 230
        d.art('Ring', lambda a, x=x: disc(a, x, 1095, 88, '#ffffff', red, 5), 0)
        d.ink(number, ANTON, 84, red, x, 1095, v='middle')
        d.ink(what, GROT, 34, ink, x, 1212)
    d.rect(0, 1330, w, 170, red, 'Foot')
    d.ink('Save it for Sunday', SURF, 74, '#fff6e6', w / 2, 1412, v='middle')
    d.save('story', 'pin-lemon-pie')


@design
def pin_packing():
    d = Board(PIN, '#ffffff')
    w, h = PIN
    blue, orange, ink = '#1f5fd0', '#ff7a3c', '#14233f'

    def bag(a):
        box(a, 0, 0, w, h, '#bfe3ff')
        cloud(a, 130, 120, 90, '#ffffff')
        cloud(a, 860, 200, 110, '#ffffff')
        box(a, 360, 330, 280, 120, 'none', 40, ink, 26)
        box(a, 90, 400, 820, 960, orange, 70)
        box(a, 90, 400, 820, 960, 'none', 70, dark(orange, .16), 12)
        for x in (190, 770):
            box(a, x, 400, 46, 960, dark(orange, .16))
            box(a, x - 12, 520, 70, 50, '#ffe08a', 8)
        box(a, 150, 470, 700, 820, '#fff8ea', 34)
        for x in (220, 780):
            disc(a, x, 1390, 46, ink)
            disc(a, x, 1390, 16, '#ffffff')
        for i in range(8):
            box(a, 205, 690 + i * 70, 40, 40, '#ffffff', 8, blue, 5)
        for i in (0, 2, 3):
            stroke(a, [(212, 708 + i * 70), (226, 724 + i * 70), (254, 684 + i * 70)], orange, 9, soft=False)
    d.art('Bag', bag, 0)
    d.ink('WEEKEND BAG', ANTON, 150, ink, w / 2, 90, maxw=820)
    d.ink('What to pack', SURF, 88, blue, w / 2, 520)
    for i, text in enumerate(('Passport, obviously', 'Two shirts, fine, three', 'The good socks', 'Charger', 'The other charger', 'A book you will not open', 'Swimsuit, just in case', 'Snacks for the first hour')):
        d.ink(text, GROT, 38, ink, 275, 710 + i * 70, 'left', 'middle', maxw=540)
    d.save('story', 'pin-weekend-bag')


@design
def pin_room():
    d = Board(PIN, '#efe9df')
    w, h = PIN
    ink, olive = '#2b2822', '#6c7350'
    d.picture('just-listed-1', 40, 40, 560, 620, focus=(.55, .5))
    d.picture('new-post-1', 620, 40, 340, 400)
    d.picture('espresso', 620, 460, 340, 200)
    d.picture('month-in-photos-2', 40, 1060, 340, 400)
    d.picture('smallroom', 400, 1060, 560, 400)
    d.ink('Seven ways to', EDIT_IT, 96, olive, w / 2, 708)
    d.ink('warm up a room', EDIT, 150, ink, w / 2, 815, fit=920)
    d.ink('NONE OF THEM IS A CARPET', SANS, 30, ink, w / 2, 985, letters=.2)
    d.save('story', 'pin-warm-room')


# ---- posts ----

@design
def post_no():
    d = Board(POST, '#ff4b2b')
    d.grain(.05)
    d.dress(d.ink('NO.', ANTON, 900, '#fff1dd', 540, 330, fit=860), 'LONG_SHADOW')
    d.ink('is a whole sentence', EDIT_IT, 130, '#fff1dd', 540, 1030, maxw=920)
    d.ink('@yourname', GROT, 36, '#fff1dd', 540, 1240)
    d.save('instagram-post', 'no')


@design
def post_soft():
    d = Board(POST, '#bfe0ff')

    def sky(a):
        box(a, 0, 0, 1080, 1350, gradient(a, ['#9fcfff', '#ffd9ec']))
        for x, y, s in ((150, 220, 120), (930, 330, 150), (160, 1120, 170), (900, 1180, 190), (560, 1290, 210)):
            cloud(a, x, y, s, '#ffffff')
    d.art('Sky', sky, 0)
    d.dress(d.ink('be', BALOO, 460, '#ff9fcf', 540, 130, tall=400, letters=.06), 'FLUFFY')
    d.dress(d.ink('soft', BALOO, 460, '#ff9fcf', 540, 600, fit=880, letters=.06), 'FLUFFY')
    d.ink('The world has enough edges.', GROT, 50, '#3a3560', 540, 1090)
    d.save('instagram-post', 'be-soft')


@design
def post_giveaway():
    d = Board(POST, '#ff5fa2')
    ink, yellow = '#3a0a26', '#ffe14a'

    def rays(a):
        sunrays(a, 540, 790, 22, 0, 1400, '#ff74b0', .5)
        confetti(a, [yellow, '#ffffff', '#7a3cff', '#35d0c0'], 90, 0, 0, 1080, 1350, 24, (120, 90, 840, 1150))
        gift(a, 540, 1060, 470, 320, '#7a3cff', yellow)
    d.art('Gift', rays, 0, seed=9)
    d.dress(d.ink('FREE', BALOO, 420, yellow, 540, 120, fit=820, letters=.05), 'BALLOON')
    d.ink('STUFF!', ANTON, 190, '#ffffff', 540, 455, letters=.04)
    d.rect(110, 1120, 860, 150, '#ffffff', 'Label', 75)
    d.ink('Like, tag a friend, cross your fingers', GROT, 42, ink, 540, 1195, v='middle', maxw=780)
    d.save('instagram-post', 'free-stuff')


@design
def post_tip():
    d = Board(POST, '#e8e4ff')
    ink, violet = '#1c1440', '#6a3df0'
    d.art('Card', lambda a: (shade(a, 90, 210, 900, 860, 44, 22, .14), box(a, 90, 210, 900, 860, '#ffffff', 44),
                             a.path('M200 1040L170 1180L330 1060Z', '#ffffff')), 0)
    d.picture('versus-2', 140, 262, 132, 132, 'ellipse')
    d.ink('Your Name', GROT, 46, ink, 304, 284, 'left')
    d.ink('@yourname', GROT_TEXT, 36, '#7d77a0', 304, 342, 'left')
    d.art('Mark', lambda a: (a.path(petal_path(590, 306, 8, 26, .14), violet), icon(a, 'check', 590, 306, 12, '#ffffff')), 0)
    d.ink('My toxic trait is\nopening the fridge\nagain, as if new\nfood had moved in\nsince last time.', GROT, 86, ink, 144, 468, 'left', spacing=.0, letters=-.02, maxw=800)
    d.ink('23:47, in front of the fridge', GROT_TEXT, 34, '#7d77a0', 146, 985, 'left')
    d.ink('same? send this to them', HAND, 76, violet, 960, 1180, 'right')
    d.save('instagram-post', 'note-to-everyone')


@design
def post_five_star():
    d = Board(POST, '#243b2f')
    cream, gold = '#f6efdd', '#f2b53c'
    d.picture('month-in-photos-3', 90, 90, 900, 560, 30, focus=(.5, .55))
    d.art('Stars', lambda a: [a.path(star_path(142 + i * 82, 742, 34), gold) for i in range(5)], 0)
    d.ink('“I came in to ask for\ndirections. That was\nfour hours ago.”', EDIT_IT, 112, cream, 92, 825, 'left', spacing=-.14)
    d.ink('George, still here', GROT, 38, gold, 96, 1230, 'left')
    d.ink('YOUR CAFE', SANS, 32, cream, 988, 1236, 'right', letters=.2)
    d.save('instagram-post', 'still-here')


@design
def post_aura_date():
    d = Board(POST, '#12101c')
    d.full('concert', (.5, .5))
    d.art('Light', lambda a: (glow(a, 100, 1300, 900, '#3c5bff', .7), glow(a, 1000, 80, 800, '#ff3d7f', .7)), 0)
    d.dress(d.ink('tonight', BLACK, 260, '#ff5a7f', 540, 430, fit=880), 'AURA')
    d.ink('DOORS AT 9. DANCING AT 9:05.', SPACE, 46, '#ffffff', 540, 780, maxw=900)
    d.ink('YOUR CLUB', SPACE, 36, '#ffffff', 80, 1230, 'left')
    d.ink('12 MAIN STREET', SPACE, 36, '#ffffff', 1000, 1230, 'right')
    d.save('instagram-post', 'tonight')


@design
def post_menu_today():
    d = Board(POST, '#22352c')
    chalk, yellow = '#f4f0e2', '#ffd76a'

    def board(a):
        box(a, 0, 0, 1080, 1350, '#a3703f')
        box(a, 44, 44, 992, 1262, '#22352c', 12)
        for i in range(14):
            x, y = a.r.uniform(90, 800), a.r.uniform(90, 1200)
            a.line([(x, y), (x + 120, y - 30), (x + 250, y + 10)], 60, 20, '#ffffff', .025)
        for y in (470, 1120):
            squiggle(a, 220, y, 640, 9, 28, yellow, 5)
        mug(a, 880, 210, 62, chalk, '#8a5a3a', '#f4f0e2')
    d.art('Board', board, 1.0, seed=3)
    d.dress(d.ink('Today', SURF, 250, chalk, 470, 130, maxw=640), 'CHALK')
    for i, (dish, price) in enumerate((('Tomato soup', '5'), ('Chicken, lemon, patience', '9'), ('Pasta like in June', '8'), ('Plum cake', '4'))):
        y = 580 + i * 132
        d.ink(dish, HAND, 86, chalk, 120, y, 'left', 'middle', maxw=720)
        d.ink(price + ' €', HAND, 92, yellow, 960, y, 'right', 'middle')
    d.ink('when it is gone, it is gone', HAND, 64, yellow, 540, 1180)
    d.save('instagram-post', 'today-menu')


# ---- stories ----

@design
def story_countdown():
    d = Board(STORY_PAGE, '#1f2bff')
    w, h = STORY_PAGE
    yellow = '#ffe94a'
    d.art('Rings', lambda a: arcs(a, w / 2, 880, 130, 130, 9, ['#3340ff', '#2933ff'], 130), 0)
    d.ink('Something\nnew in', GROT, 130, '#ffffff', w / 2, 190, spacing=-.14, letters=-.03)
    d.dress(d.ink('3', ANTON, 900, yellow, w / 2, 560, tall=640), 'SPLICE')
    d.ink('days', SURF, 210, '#ffffff', w / 2, 1270)
    d.rect(140, 1600, w - 280, 140, '#ffffff', 'Button', 70)
    d.ink('Remind me', GROT, 60, '#1f2bff', w / 2, 1670, v='middle')
    d.save('story', 'three-days')


@design
def story_player():
    d = Board(STORY_PAGE, '#c9b8a4')
    w, h = STORY_PAGE
    ink = '#2c2018'
    d.picture('front-page-1', 130, 260, 820, 820, 36, gray=True)
    d.ink('Long way down', GROT, 76, ink, 130, 1150, 'left', maxw=640)
    d.ink('Your Name, new episode', GROT_TEXT, 44, ink, 130, 1246, 'left')

    def player(a):
        a.path(heart_path(908, 1196, 36), 'none', ink, 7)
        box(a, 130, 1380, 820, 10, '#a8947e', 5)
        box(a, 130, 1380, 300, 10, ink, 5)
        disc(a, 430, 1385, 19, ink)
        disc(a, 540, 1590, 92, ink)
        icon(a, 'play', 540, 1590, 38, '#c9b8a4')
        for s in (-1, 1):
            for k in (0, 46):
                x = 540 + s * (210 + k)
                poly(a, [(x - s * 20, 1556), (x + s * 26, 1590), (x - s * 20, 1624)], ink)
    d.art('Player', player, 0)
    d.ink('12:04', SPACE, 30, ink, 130, 1420, 'left')
    d.ink('-31:27', SPACE, 30, ink, 950, 1420, 'right')
    d.ink('listen while you do the dishes', HAND, 70, ink, w / 2, 1760)
    d.save('story', 'now-playing')


@design
def story_poll_cake():
    d = Board(STORY_PAGE, '#ffd0e0')
    w, h = STORY_PAGE
    red, ink = '#e02f5b', '#4a1226'

    def table(a):
        a.path(scallop(-60, 1480, w + 120, 700, 108), '#ffffff')
        for i in range(12):
            for j in range(4):
                disc(a, 40 + i * 94 + (j % 2) * 47, 1560 + j * 94, 12, red)
        disc(a, w / 2, 1470, 330, '#ffffff', ry=54)
        disc(a, w / 2, 1462, 300, '#f7e3ea', ry=44)
        tiered_cake(a, w / 2, 1450, 430, ['#ff8fb0', '#ffe2a0', '#ff8fb0'], '#ffffff')
    d.art('Cake', table, 0, seed=2)
    d.ink('Is it too early', SOFT, 128, ink, w / 2, 180, maxw=940)
    d.ink('for cake?', SURF, 210, red, w / 2, 330)
    for i, (text, back, c) in enumerate((('Never', red, '#ffffff'), ('It is 7 am', '#ffffff', ink))):
        d.rect(90 + i * 460, 640, 440, 150, back, 'Answer', 75)
        d.ink(text, GROT, 56, c, 310 + i * 460, 715, v='middle')
    d.save('story', 'too-early-for-cake')


# ---- thumbnails ----

@design
def thumb_mistakes():
    d = Board(THUMB, '#ffdd33')
    w, h = THUMB
    d.art('Dots', lambda a: (halftone(a, 0, 0, w, h, 34, '#ffc400', 180), a.path(burst_path(930, 400, 26, 330, 420, 4), '#ff3b30')), 0)
    d.place('did-you-hear-1', 640, 130, 660, flip=True)
    d.dress(d.ink('7 BIG', ANTON, 200, '#ffffff', 50, 70, 'left', tall=180), 'COMIC')
    d.dress(d.ink('MISTAKES', ANTON, 200, '#ff3b30', 50, 300, 'left', fit=640), 'COMIC')
    d.ink('I made all of them', GROT, 62, '#16130c', 56, 600, 'left')
    d.save('thumbnail', 'seven-mistakes')


@design
def thumb_cheap():
    d = Board(THUMB, '#101418')
    w, h = THUMB
    d.art('Halves', lambda a: (box(a, 0, 0, w / 2, h, '#2ec27e'), box(a, w / 2, 0, w / 2, h, '#8a5cff'),
                               poly(a, [(w / 2 - 50, 0), (w / 2 + 40, 0), (w / 2 + 50, h), (w / 2 - 40, h)], '#ffffff')), 0)
    d.place('small-cup-1', 60, 180, 480, shadow=(8, 18, '#0c4a30', 24, .45))
    d.place('first-sip-1', 760, 160, 450, shadow=(8, 18, '#2a1260', 24, .45))
    d.dress(d.ink('1 €', ANTON, 190, '#ffffff', 300, 40, tall=160), 'COMIC')
    d.dress(d.ink('12 €', ANTON, 190, '#ffe14a', 970, 40, tall=160), 'COMIC')
    d.art('Seal', lambda a: disc(a, w / 2, 400, 74, '#15121f', '#ffffff', 9), 0)
    d.ink('VS', ANTON, 76, '#ffffff', w / 2, 400, v='middle')
    d.rect(w / 2 - 350, 596, 700, 100, '#15121f', 'Label', 50)
    d.ink('Which coffee wins?', GROT, 58, '#ffffff', w / 2, 646, v='middle')
    d.save('thumbnail', 'cheap-coffee')


@design
def thumb_sleep():
    d = Board(THUMB, '#0d1330')
    w, h = THUMB
    d.picture('month-in-photos-2', 620, 0, 660, h, focus=(.5, .5))
    d.ink('I slept', SOFT, 150, '#ffffff', 60, 110, 'left')
    d.dress(d.ink('10 HOURS', ANTON, 210, '#ffb52e', 60, 290, 'left', fit=620), 'NEON')
    d.ink('for a week', SURF, 120, '#ffffff', 60, 520, 'left')
    d.save('thumbnail', 'ten-hours')
