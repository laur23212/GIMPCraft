# Tickets, tags, labels, coupons and badges. make-more-templates.py reads this file, it does not
# run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | covers, tickets, banners and more | created
"""

TICKET = (2000, 800)
TAG = (900, 1500)


def ticket_path(w, h, k, cut, r=46, x=0, y=0):
    """A ticket with a round bite above and below the line where it is torn."""
    return ('M%.1f %.1fH%.1fa%d %d 0 0 0 %d 0H%.1fV%.1fH%.1fa%d %d 0 0 0 -%d 0H%.1fZ' % (
        x + k, y + k, x + cut - r, r, r, 2 * r, x + w - k, y + h - k, x + cut + r, r, r, 2 * r, x + k))


def bars(a, x, y, w, h, color, down=False):
    """A barcode, lying or standing."""
    if not down:
        return barcode(a, x, y, w, h, color)
    a.group(lambda: barcode(a, 0, 0, h, w, color), 'translate(%.1f %.1f) rotate(90)' % (x + w, y))


def standing(d, text, font_name, size, value, x, y, letters=0.0, turn=-90, spacing=0.0):
    """A text that reads from the bottom up, x, y is its middle."""
    layer = d.words(text, font_name, size, value, d.w / 2, d.h / 2, letters=letters, spacing=spacing)
    layer = layer.transform_rotate(math.radians(turn), True, 0, 0)
    layer.set_offsets(int(x - layer.get_width() / 2), int(y - layer.get_height() / 2))
    return layer


# ---- tickets ----

@design
def concert_ticket():
    d = Board(TICKET, '#1a1220')
    w, h = TICKET
    pink, cream = '#ff4f7b', '#fff1e0'
    d.picture('concert', 0, 0, 1500, h, focus=(.5, .7))
    d.art('Light', lambda a: (glow(a, 200, 120, 900, pink, .95), glow(a, 1350, 60, 640, '#ffb03a', .8)), 0)
    d.rect(1500, 0, 500, h, pink, 'Stub')
    d.art('Tear', lambda a: a.path('M1500 0V800', 'none', cream, 8, dash='4 26'), 0)
    d.ink('LOUD', ANTON, 500, cream, 70, 80, 'left', tall=390)
    d.ink('and a little late', EDIT_IT, 130, cream, 80, 510, 'left')
    d.ink('SATURDAY 14 MAY', SAIRA, 62, cream, 82, 675, 'left', letters=.04)
    d.ink('DOORS 8 PM, YOUR ARENA', SAIRA, 62, cream, 1420, 675, 'right', letters=.04)
    d.ink('ROW', SAIRA, 46, '#1a1220', 1580, 80, 'left')
    d.ink('SEAT', SAIRA, 46, '#1a1220', 1790, 80, 'left')
    d.ink('C', ANTON, 190, '#1a1220', 1580, 145, 'left')
    d.ink('14', ANTON, 190, '#1a1220', 1790, 145, 'left')
    d.art('Code', lambda a: (box(a, 1560, 400, 380, 230, '#fff1e0', 14), barcode(a, 1590, 430, 320, 170, '#1a1220')), 0)
    d.ink('No. 004 512', SPACE, 38, '#1a1220', 1750, 685)
    d.save('ticket', 'concert-ticket', 300)


@design
def cinema_ticket():
    d = Board(TICKET, '#23406b')
    w, h = TICKET
    cream, red, ink = '#fbeccb', '#d8342a', '#2a1a14'

    def paper(a):
        a.path(ticket_path(w, h, 50, 1480, 50), cream)
        box(a, 90, 90, 1330, 620, 'none', 20, red, 7)
        box(a, 104, 104, 1302, 592, 'none', 14, red, 2.5)
        box(a, 1560, 90, 350, 620, red, 20)
        a.path('M1480 120V680', 'none', red, 7, dash='2 24')
        popcorn(a, 1210, 430, 230)
        for x, y, r in ((960, 200, 26), (1020, 560, 20), (930, 480, 14)):
            a.path(star_path(x, y, r), red)
    d.art('Ticket', paper, 0)
    d.ink('The Small Screen', SURF, 84, red, 160, 150, 'left')
    d.ink('ADMIT TWO', SLAB, 190, ink, 160, 290, 'left', fit=780)
    d.ink('and one bag of popcorn', EDIT_IT, 76, ink, 164, 450, 'left')
    for x, title, text in ((164, 'DATE', '12 April'), (430, 'TIME', '8:30 pm'), (690, 'ROOM', 'Two')):
        d.ink(title, SANS, 28, red, x, 560, 'left', letters=.2)
        d.ink(text, GROT, 46, ink, x, 606, 'left')
    standing(d, 'ADMIT TWO', SLAB, 76, cream, 1680, 400)
    standing(d, 'ROW F, SEATS 7 AND 8', SANS, 38, cream, 1820, 400, letters=.1)
    d.save('ticket', 'cinema-ticket', 300)


@design
def raffle_ticket():
    d = Board(TICKET, '#ffffff')
    w, h = TICKET
    green, cream, gold = '#0f6b4a', '#fff7e0', '#ffc93c'

    def paper(a):
        box(a, 0, 0, w, h, '#f1e4c4')
        a.path(ticket_path(w, h, 40, 520, 46), green)
        a.path(notched(590, 90, 1320, 620, 54), 'none', gold, 7)
        a.path(notched(608, 108, 1284, 584, 50), 'none', gold, 2.5)
        a.path('M520 110V690', 'none', cream, 7, dash='2 24')
        for x in (750, 1750):
            a.path(star_path(x, 250, 38), gold)
            a.path(star_path(x, 560, 38), gold)
    d.art('Ticket', paper, 0)
    d.ink('THE SPRING FAIR', SANS, 42, cream, 1250, 160, letters=.26)
    d.ink('Raffle', SURF, 220, gold, 1250, 222)
    d.ink('First prize: a very large ham', GROT, 50, cream, 1250, 570, maxw=860)
    d.ink('2 €  ·  Draw at 6 pm  ·  Be there', GROT_TEXT, 38, cream, 1250, 638)
    d.ink('No.', EDIT_IT, 90, gold, 280, 180)
    d.ink('0421', ANTON, 190, cream, 280, 300, fit=330)
    d.ink('Name', GROT_TEXT, 32, cream, 110, 560, 'left')
    d.rect(110, 660, 340, 4, cream, 'Line')
    d.save('ticket', 'raffle-ticket', 300)


@design
def trip_voucher():
    d = Board(TICKET, '#eaf4ff')
    w, h = TICKET
    blue, red, ink = '#1546b0', '#ff4b33', '#101c3a'
    d.rect(0, 0, w, 150, blue, 'Head')
    d.ink('SURPRISE AIRLINES', SPACE, 62, '#ffffff', 70, 76, 'left', 'middle')
    d.ink('BOARDING PASS', SPACE, 46, '#ffffff', 1390, 76, 'right', 'middle')
    d.art('Lines', lambda a: (a.path('M1460 0V800', 'none', '#9db8e6', 7, dash='2 24'),
                              a.path('M520 330C680 190 800 190 960 330', 'none', red, 7, dash='18 20'),
                              poly(a, [(672, 236), (812, 172), (770, 300), (736, 256)], red), poly(a, [(736, 256), (812, 172), (752, 276)], dark(red, .25)), poly(a, [(736, 256), (752, 276), (734, 298)], dark(red, .4))), 0)
    d.ink('HOM', ANTON, 260, ink, 70, 250, 'left', tall=200)
    d.ink('SEA', ANTON, 260, ink, 1390, 250, 'right', tall=200)
    d.ink('Home', GROT_TEXT, 38, blue, 74, 480, 'left')
    d.ink('The seaside', GROT_TEXT, 38, blue, 1390, 480, 'right')
    d.ink('yes, really', HAND, 76, red, 740, 372)
    for x, title, text in ((74, 'PASSENGER', 'Your Love'), (470, 'DATE', '1 July'), (740, 'SEAT', 'Window'), (1070, 'LUGGAGE', 'Swimsuit')):
        d.ink(title, SPACE, 28, blue, x, 600, 'left')
        d.ink(text, GROT, 54, ink, x, 650, 'left')
    d.picture('month-in-photos-7', 1520, 190, 410, 340, 24)
    d.art('Code', lambda a: barcode(a, 1520, 590, 410, 130, ink), 0)
    d.ink('Scratch nothing. Just pack.', GROT_TEXT, 27, ink, 1725, 742, maxw=410)
    d.ink('FOR TWO', SPACE, 46, '#ffffff', 1725, 76, v='middle')
    d.save('ticket', 'surprise-trip', 300)


@design
def spa_voucher():
    d = Board(TICKET, '#e7dfd2')
    w, h = TICKET
    green, cream = '#4d5a45', '#fbf7ef'

    def stones(a):
        box(a, 0, 0, 760, h, '#cfc3b0')
        disc(a, 380, 820, 470, '#c2b49e')
        for x, y, rx, ry, c in ((380, 690, 250, 74, '#6b665e'), (392, 570, 196, 62, '#837c72'), (372, 466, 148, 52, '#5c5851'), (386, 384, 100, 38, '#938b7f')):
            disc(a, x, y, rx, c, ry=ry)
            disc(a, x - rx * .2, y - ry * .36, rx * .56, light(c, .18), ry=ry * .28)
        a.sprig([(60, 830), (120, 560), (70, 260)], '#6d7c60', 120, 8, .36, 48, thick=6)
        a.sprig([(700, 830), (660, 600), (720, 330)], '#7f8f70', 110, 7, .36, 48, thick=6)
    d.art('Stones', stones, 0, seed=4)
    d.place('white-flower-save-the-date-1', 236, 130, 300)
    d.ink('One hour of', EDIT, 130, green, 860, 120, 'left')
    d.ink('nothing', EDIT_IT, 330, green, 850, 255, 'left')
    d.ink('GIFT VOUCHER FOR A MASSAGE', SANS, 34, green, 864, 560, 'left', letters=.2)
    for x, text in ((864, 'For'), (1390, 'From')):
        d.ink(text, EDIT_IT, 54, green, x, 650, 'left')
        d.rect(x + 110, 696, 370, 3, green, 'Line')
    d.save('ticket', 'spa-voucher', 300)


@design
def sale_coupon():
    d = Board(TICKET, '#ff5c38')
    w, h = TICKET
    cream, ink = '#fff3dd', '#22120c'

    def paper(a):
        box(a, 56, 56, w - 112, h - 112, cream, 30)
        a.path(box_path(86, 86, w - 172, h - 172, 20), 'none', ink, 7, dash='30 22')
        # scissors on the line
        a.group(lambda: (disc(a, -34, -20, 20, 'none', ink, 8), disc(a, -34, 20, 20, 'none', ink, 8), stroke(a, [(-18, -12), (54, 20)], ink, 9), stroke(a, [(-18, 12), (54, -20)], ink, 9)), 'translate(300 86) scale(1.1)')
        a.path(burst_path(1560, 400, 26, 236, 268), '#ff5c38')
    d.art('Paper', paper, 0)
    d.ink('20%', ANTON, 560, '#ff5c38', 150, 200, 'left', fit=640)
    d.ink('off, if you\nsay please', SURF, 104, ink, 850, 240, 'left', spacing=-.28)
    d.ink('One coupon, one person, one please. Until 30 June in all shops.', GROT_TEXT, 36, ink, 154, 630, 'left', maxw=1050)
    d.ink('PLEASE\n20', GROT, 100, cream, 1560, 400, v='middle', spacing=-.2)
    d.save('ticket', 'please-coupon', 300)


# ---- tags and labels ----

@design
def price_tag():
    d = Board(TAG, '#ffffff')
    w, h = TAG
    terra, cream = '#bb5a3c', '#f8efe2'

    def tag(a):
        box(a, 0, 0, w, h, '#e9ddc9')
        a.path('M%d %dL%d %dH%dL%d %dV%dH%dZ' % (60, 300, 250, 60, w - 250, w - 60, 300, h - 60, 60), cream)
        disc(a, w / 2, 190, 44, '#e9ddc9')
        disc(a, w / 2, 190, 60, 'none', terra, 9)
        a.path('M%d %dL%d %dH%dL%d %dV%dH%dZ' % (92, 312, 264, 94, w - 264, w - 92, 312, h - 92, 92), 'none', terra, 4)
        for t in (-54, -18, 18, 54):
            a.leaf(w / 2, 560, t - 90, 150, terra, .36, .04, half=False)
        a.path('M%d 575h120' % (w / 2 - 60), 'none', terra, 7)
    d.art('Tag', tag, 0)
    d.ink('Sewn by', EDIT_IT, 92, terra, w / 2, 680)
    d.ink('HAND', GLOOCK, 250, terra, w / 2, 790, fit=600)
    d.ink('slowly, with tea', EDIT_IT, 72, terra, w / 2, 1000)
    d.ink('100% LINEN', SANS, 38, terra, w / 2, 1180, letters=.2)
    d.ink('Wash at 30, hang in the wind', GROT_TEXT, 32, terra, w / 2, 1244)
    d.ink('49 €', GROT, 64, terra, w / 2, 1326)
    d.save('ticket', 'linen-tag', 300)


@design
def jam_label():
    d = Board((1500, 900), '#c3223f')
    w, h = 1500, 900
    cream, green = '#fff5e6', '#3e6b3b'

    def label(a):
        for i in range(-2, 24):
            for j in range(-1, 14):
                if (i + j) % 2 == 0:
                    box(a, i * 75, j * 75, 75.3, 75.3, '#cf3a54')
        a.path(scallop(130, 110, w - 260, h - 220, 76), cream)
        a.path(scallop(168, 148, w - 336, h - 296, 66), 'none', '#c3223f', 4)

        def berry(x, y, s, t):
            def one():
                a.shape([(-.62, -.5), (0, -.68), (.62, -.5), (.72, .05), (.36, .66), (0, .92), (-.36, .66), (-.72, .05)] and [(u * s, v * s) for u, v in ((-.62, -.5), (0, -.66), (.62, -.5), (.74, .02), (.4, .62), (0, .92), (-.4, .62), (-.74, .02))], '#dc2f45')
                for u, v in ((-.36, -.2), (0, -.3), (.36, -.2), (-.46, .14), (-.15, .08), (.16, .08), (.46, .14), (-.28, .42), (.02, .38), (.3, .42), (0, .68)):
                    a.leaf(u * s, v * s, 90, s * .13, '#ffe08a', .5, 0, half=False)
                for k in range(6):
                    a.leaf(0, -s * .6, k * 36 - 180 + 0, s * .5, green, .36, .1, half=False)
                a.line([(0, -s * .6), (s * .08, -s * 1.05)], s * .1, s * .07, green)
            a.group(one, 'translate(%.1f %.1f) rotate(%.1f)' % (x, y, t))
        berry(330, 430, 118, -14)
        berry(450, 590, 90, 16)
        berry(w - 330, 430, 118, 14)
        berry(w - 450, 590, 90, -16)
        a.daisy(260, 620, 92)
        a.daisy(w - 260, 620, 92)
    d.art('Label', label, 0, seed=2)
    d.ink('STRAWBERRY', SANS, 48, green, w / 2, 220, letters=.24)
    d.ink('Jam', SURF, 250, '#c3223f', w / 2, 300)
    d.ink('eat with a spoon,\nnobody is looking', EDIT_IT, 50, green, w / 2, 580, spacing=-.02)
    d.ink('JUNE 2027', SANS, 32, '#c3223f', w / 2, 705, letters=.2)
    d.save('ticket', 'strawberry-jam', 300)


@design
def candle_label():
    d = Board((1200, 1200), '#26302b')
    w = 1200
    gold, cream = '#d9b87a', '#f4ecdc'

    def ring(a):
        disc(a, 600, 600, 560, '#1d2521')
        disc(a, 600, 600, 540, 'none', gold, 5)
        disc(a, 600, 600, 522, 'none', gold, 2)
        for side in (1, -1):
            for i in range(11):
                t = 90 + side * (14 + i * 9.5)
                p = polar(600, 600, t, 452)
                a.leaf(*p, t + side * 62, 74, gold, .4, .06, half=False)
                a.leaf(*p, t + side * 130, 62, gold, .4, .06, half=False)
            arc = [polar(600, 600, 90 + side * (8 + i * 9), 452) for i in range(13)]
            stroke(a, arc, gold, 4)
        a.candle(600, 430, 74, 120, cream, '#f2b34a')
    d.art('Ring', ring, 0, seed=5)
    d.ink('Rain on', EDIT, 150, cream, 600, 480)
    d.ink('warm stone', EDIT_IT, 150, gold, 600, 625)
    d.ink('FIG · MOSS · A LITTLE SMOKE', SANS, 32, cream, 600, 820, letters=.16)
    d.ink('40 hours', GROT_TEXT, 32, gold, 600, 888)
    d.save('ticket', 'candle-label', 300)


@design
def gift_tags():
    d = Board((2100, 1500), '#f3ead8')
    red, green, cream, gold = '#c8302c', '#1f5b43', '#fff8ea', '#e0ac3f'
    w, h = 2100, 1500

    def tags(a):
        for i in range(8):
            x, y = 60 + (i % 4) * 505, 70 + (i // 4) * 710
            ww, hh = 465, 650
            back = (red, green, cream, gold, cream, gold, red, green)[i]
            line = (cream, cream, red, cream, green, green, cream, cream)[i]
            a.path('M%d %dl80 -90h%dl80 90v%dh-%dZ' % (x, y + 90, ww - 160, hh - 90, ww), back)
            disc(a, x + ww / 2, y + 62, 20, '#f3ead8', line, 6)
            a.path('M%d %dl72 -80h%dl72 80v%dh-%dZ' % (x + 20, y + 98, ww - 184, hh - 118, ww - 40), 'none', line, 4)
            cx, cy = x + ww / 2, y + 255
            if i == 0:
                fir(a, cx, cy + 110, 230, cream)
            elif i == 1:
                snowflake(a, cx, cy, 110, cream, 9)
            elif i == 2:
                bauble(a, cx, cy + 20, 86, red, 60)
            elif i == 3:
                a.path(star_path(cx, cy, 116), cream)
            elif i == 4:
                gift(a, cx, cy + 90, 180, 130, green, red)
            elif i == 5:
                house(a, cx, cy + 90, 180, 120, cream, green, snow='#ffffff', door=red)
            elif i == 6:
                bear(a, cx, cy + 10, 96)
            else:
                for t in (-150, -90, -30):
                    a.leaf(cx, cy + 20, t, 120, '#8fc49d', .42, .05)
                for q in ((-24, 28), (24, 28), (0, -6)):
                    disc(a, cx + q[0], cy + 20 + q[1], 24, red)
    d.art('Tags', tags, 0, seed=7)
    for i, text in enumerate(('Not socks', 'For you', 'Open last', 'You star', 'Shake me', 'From us', 'Bear hug', 'Kiss me')):
        x, y = 60 + (i % 4) * 505 + 232, 70 + (i // 4) * 710
        c = (cream, cream, red, '#5a3a08', green, green, cream, cream)[i]
        d.ink(text, SURF, 76, c, x, y + 410, maxw=370)
        d.ink('To: ................', GROT_TEXT, 30, c, x, y + 540)
        d.ink('From: .............', GROT_TEXT, 30, c, x, y + 586)
    d.save('ticket', 'gift-tags', 300)


# ---- badges ----

@design
def event_badge():
    d = Board((1050, 1500), '#101820')
    w, h = 1050, 1500
    lime, cream = '#c6ff4a', '#ffffff'

    def back(a):
        arcs(a, w, 0, 260, 90, 6, ['#1c2a36', '#22333f'], 90)
        box(a, w / 2 - 90, 50, 180, 34, '#ffffff', 17)
        box(a, 0, 1210, w, 290, lime)
    d.art('Back', back, 0)
    d.ink('The Good\nMeeting', GROT, 110, cream, 80, 150, 'left', spacing=-.16)
    d.ink('2 DAYS · 14 TALKS · NO ROLL CALL', SPACE, 30, lime, 82, 410, 'left')
    d.picture('thirty-days-1', 80, 520, 420, 480, 30, focus=(.5, .3))
    d.ink('Andrei', GROT, 130, cream, 80, 1050, 'left', letters=-.03)
    d.ink('Your Company', GROT_TEXT, 42, cream, 540, 930, 'left')
    d.ink('ask me\nabout my\nsourdough', HAND, 84, lime, 540, 550, 'left', spacing=-.16)
    d.ink('SPEAKER', ANTON, 210, '#101820', w / 2, 1355, v='middle', fit=w - 200)
    d.save('ticket', 'event-badge', 300)


@design
def door_hanger():
    d = Board((900, 2250), '#ffffff')
    w, h = 900, 2250
    night, yellow = '#1e2352', '#ffd76a'

    def hanger(a):
        box(a, 0, 0, w, h, '#d9dced')
        a.path(box_path(40, 40, w - 80, h - 80, 90), night)
        disc(a, w / 2, 340, 210, '#d9dced')
        a.path('M%d 340L40 200V330L%d 400Z' % (w / 2 - 190, w / 2 - 190), '#d9dced')
        for i in range(36):
            x, y = a.r.uniform(80, w - 80), a.r.uniform(600, 1350)
            disc(a, x, y, a.r.uniform(3, 8), yellow, opacity=.7)
        disc(a, 450, 1010, 250, yellow)
        # the moon sleeps
        for s in (-1, 1):
            a.path('M%.1f 980q44 44 88 0' % (450 + s * 100 - 44), 'none', night, 13)
            disc(a, 450 + s * 150, 1070, 32, '#ffb38a', opacity=.8)
        a.path('M424 1080q26 26 52 0', 'none', night, 12)
        poly(a, [(240, 860), (520, 740), (770, 620), (700, 900)], '#e8527a')
        a.path('M232 872Q450 690 700 900', 'none', '#ffffff', 44)
        disc(a, 786, 612, 42, '#ffffff')
        cloud(a, 190, 1290, 110, '#3b428a')
        cloud(a, 700, 1330, 130, '#3b428a')
    d.art('Hanger', hanger, 0, seed=6)
    d.ink('Please', SURF, 150, yellow, w / 2, 1500)
    d.ink('DO NOT\nDISTURB', ANTON, 190, '#ffffff', w / 2, 1690, spacing=-.3)
    d.ink('unless there are pancakes', GROT, 44, yellow, w / 2, 2110)
    d.save('ticket', 'do-not-disturb', 300)
