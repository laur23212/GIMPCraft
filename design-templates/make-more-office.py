# For work: brochures, invoices, letters, newsletters, infographics, flyers, slides and reports.
# make-more-templates.py reads this file, it does not run alone.
"""exports: the designs marked with @design
used_by: make-more-templates.py
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | covers, tickets, banners and more | created
"""

TALL = (1080, 2700)             # for a long picture in a blog


# ---- a folded brochure: three panels, two sides ----

@design
def brochure_outside():
    d = Board(WIDE_A4, '#f5efe4')
    w, h = WIDE_A4
    p = w / 3
    green, clay = '#1f3d33', '#e2693c'
    # the left panel is folded in, the middle one is the back, the right one is the front
    d.rect(0, 0, p, h, clay, 'Inside flap')
    d.ink('Rooms that\nlet you\nbreathe', EDIT_IT, 150, '#fff6e8', 80, 110, 'left', spacing=-.18)
    d.ink('We take away three things\nbefore we add one. Most homes\nneed less than they think.', GROT_TEXT, 34, '#fff6e8', 84, 640, 'left', spacing=.06)
    d.picture('new-post-1', 80, 900, p - 160, 640, shape=24)
    d.art('Mark', lambda a: (arcs(a, p * 1.5, 360, 34, 30, 4, clay, 9, 180, 360), box(a, p * 1.5 - 128, 372, 256, 9, clay)), 0)
    d.ink('YOUR STUDIO', SANS, 40, green, p * 1.5, 430, letters=.28)
    for i, (title, line) in enumerate((('Visit', '12 Main Street, your town'), ('Call', '0700 000 000'), ('Write', 'hello@yourwebsite.com'))):
        y = 980 + i * 150
        d.ink(title, EDIT_IT, 58, clay, p * 1.5, y)
        d.ink(line, GROT_TEXT, 32, green, p * 1.5, y + 74)
    d.picture('just-listed-1', 2 * p, 0, p + 2, 1010, focus=(.6, .5))
    d.rect(2 * p, 1010, p + 2, h - 1010, green, 'Front')
    d.ink('Interior', EDIT, 200, '#f5efe4', 2 * p + 70, 1080, 'left')
    d.ink('calm', EDIT_IT, 250, '#f0a878', 2 * p + 70, 1235, 'left')
    d.ink('DESIGN FOR HOMES WITH PEOPLE IN THEM', SANS, 24, '#f5efe4', 2 * p + 74, 1550, 'left', letters=.12)
    d.save('document', 'brochure-outside', 200)


@design
def brochure_inside():
    d = Board(WIDE_A4, '#f5efe4')
    w, h = WIDE_A4
    p = w / 3
    green, clay, pale = '#1f3d33', '#e2693c', '#e6dcc8'
    d.rect(p, 0, p, h, pale, 'Middle')
    d.picture('brightroom', 80, 90, p - 160, 560, 24)
    d.ink('How we work', EDIT, 104, green, 80, 730, 'left')
    for i, (title, line) in enumerate((('We visit', 'One hour, one coffee, and we\nopen every cupboard.'), ('We draw', 'Two ideas, one brave and\none sensible.'), ('We build', 'Six weeks. You keep living\nat home.'))):
        y = 890 + i * 222
        d.ink(str(i + 1), EDIT_IT, 150, clay, 84, y, 'left')
        d.ink(title, GROT, 42, green, 210, y + 4, 'left')
        d.ink(line, GROT_TEXT, 31, green, 210, y + 62, 'left', spacing=.04)
    d.ink('What it costs', EDIT, 104, green, p * 1.5, 110)
    for i, (title, price, line) in enumerate((('A room', '900 €', 'plan, colors, a shopping list'), ('A home', '3.200 €', 'everything, room by room'), ('A rescue', '120 €', 'one evening, your furniture,\nour opinions'))):
        y = 300 + i * 420
        d.rect(p + 80, y, p - 160, 370, '#fffaf0', 'Card', 24)
        d.ink(title, EDIT_IT, 74, clay, p + 130, y + 52, 'left')
        d.ink(price, ANTON, 110, green, p + 130, y + 150, 'left')
        d.ink(line, GROT_TEXT, 31, green, p + 130, y + 282, 'left', spacing=-.02)
    d.picture('smallroom', 2 * p + 80, 90, p - 160, 420, 24)
    d.picture('espresso', 2 * p + 80, 540, (p - 190) / 2, 340, 24)
    d.picture('month-in-photos-2', 2 * p + 110 + (p - 190) / 2, 540, (p - 190) / 2, 340, 24)
    d.ink('“They moved one\nlamp and my whole\nlife made sense.”', EDIT_IT, 84, green, 2 * p + 80, 975, 'left', spacing=-.12)
    d.ink('Maria, still moving lamps', GROT_TEXT, 31, clay, 2 * p + 84, 1290, 'left')
    d.rect(2 * p + 80, 1410, p - 160, 130, clay, 'Button', 65)
    d.ink('yourwebsite.com', GROT, 46, '#fff6e8', 2.5 * p, 1475, v='middle')
    d.save('document', 'brochure-inside', 200)


# ---- paper with numbers ----

def _invoice_rows(d, x, y, w, rows, font_name, ink, size=32, step=86, line=None):
    for what, many, price, total in rows:
        d.ink(what, font_name, size, ink, x, y, 'left', 'middle')
        d.ink(many, font_name, size, ink, x + w * .62, y, 'center', 'middle')
        d.ink(price, font_name, size, ink, x + w * .8, y, 'right', 'middle')
        d.ink(total, font_name, size, ink, x + w, y, 'right', 'middle')
        if line:
            d.rule(x + w / 2, y + step / 2, w, line, 2)
        y += step
    return y


@design
def invoice_plain():
    d = Board(PAGE_A4, '#fbfaf6')
    w, h = PAGE_A4
    ink, blue = '#15171c', '#2b46ff'
    d.ink('Invoice', GROT, 330, ink, 110, 120, 'left', letters=-.05, fit=1120)
    d.art('Dot', lambda a: disc(a, w - 210, 360, 52, blue), 0)
    for x, title, text in ((112, 'From', 'Your Name\n12 Main Street\nhello@yourwebsite.com'), (650, 'To', 'The Nice Client\n4 Hill Road\nthat never pays late'), (1188, 'Details', 'No. 027\n1 March 2027\nDue 15 March')):
        d.ink(title, GROT, 32, blue, x, 560, 'left')
        d.ink(text, GROT_TEXT, 32, ink, x, 622, 'left', spacing=.12)
    d.rule(w / 2, 870, w - 220, ink, 5)
    _invoice_rows(d, 112, 920, w - 224, (('What', 'Hours', 'Rate', 'Total'),), GROT, blue, 30)
    y = _invoice_rows(d, 112, 1010, w - 224, (('Website, first idea', '8', '40 €', '320 €'), ('Website, the idea you chose', '12', '40 €', '480 €'), ('Making the logo bigger', '1', '40 €', '40 €'), ('Making it small again', '1', '0 €', '0 €')), GROT_TEXT, ink, 34, 100, '#dcd9cf')
    d.rect(w - 112 - 700, 1520, 700, 210, blue, 'Total', 30)
    d.ink('Total', GROT, 50, '#ffffff', w - 760, 1625, 'left', 'middle')
    d.ink('840 €', GROT, 120, '#ffffff', w - 160, 1625, 'right', 'middle', letters=-.03)
    d.ink('Pay to', GROT, 32, blue, 112, 1530, 'left')
    d.ink('Your Bank\nAccount: 0000 0000 0000\nReference: 027', GROT_TEXT, 32, ink, 112, 1592, 'left', spacing=.12)
    d.ink('Thank you. Truly.', EDIT_IT, 130, ink, 112, 2110, 'left')
    d.save('document', 'invoice', 200)


@design
def invoice_warm():
    d = Board(PAGE_A4, '#fff3e2')
    w, h = PAGE_A4
    ink, rose, red = '#40201c', '#f7c9b8', '#d9482f'

    def shapes(a):
        a.shape([(-60, -60), (760, -60), (700, 190), (420, 330), (180, 560), (-60, 620)], rose)
        a.shape([(w + 60, h - 560), (w - 210, h - 470), (w - 420, h - 210), (w - 760, h - 90), (w - 800, h + 60), (w + 60, h + 60)], rose)
        for x, y, t, c in ((w - 150, h - 120, -120, red), (w - 110, h - 190, -95, red), (w - 230, h - 70, -150, red)):
            a.leaf(x, y, t, 230, c, .36, .08, half=True)
    d.art('Shapes', shapes, 0, seed=5)
    d.ink('YOUR BAKERY', SANS, 36, ink, 120, 130, 'left', letters=.26)
    d.ink('Invoice', SURF, 230, red, w - 120, 130, 'right')
    d.ink('No. 112, 1 March 2027', GROT_TEXT, 34, ink, w - 124, 490, 'right')
    d.ink('For', SURF, 62, red, 120, 700, 'left')
    d.ink('The Wedding of Ana and Tom\nThe Old Barn, Hill Road', GROT_TEXT, 36, ink, 124, 806, 'left', spacing=.1)
    _invoice_rows(d, 124, 1040, w - 248, (('ITEM', 'PIECES', 'EACH', 'TOTAL'),), SANS, red, 30)
    _invoice_rows(d, 124, 1130, w - 248, (('Cake, three floors', '1', '180 €', '180 €'), ('Small cakes for small guests', '40', '2 €', '80 €'), ('Bread, because of the grandmother', '6', '5 €', '30 €'), ('Delivery, very slowly', '1', '20 €', '20 €')), GROT_TEXT, ink, 34, 98, '#eecfb8')
    d.ink('310 €', SOFT, 190, red, w - 124, 1620, 'right')
    d.ink('all together', EDIT_IT, 70, ink, w - 128, 1810, 'right')
    d.ink('Please pay by 15 March\nAccount: 0000 0000 0000', GROT_TEXT, 34, ink, 124, 1640, 'left', spacing=.12)
    d.ink('Made with butter\nand good intentions', EDIT_IT, 84, ink, 124, 2040, 'left', spacing=-.1)
    d.save('document', 'bakery-invoice', 200)


@design
def letterhead():
    d = Board(PAGE_A4, '#ffffff')
    w, h = PAGE_A4
    ink, green = '#1d2521', '#2f6b4f'

    def leaves(a):
        box(a, 0, h - 26, w, 60, green)
        a.sprig([(w - 40, -40), (w - 190, 230), (w - 170, 560)], '#dfe9df', 200, 7, .4, 48, thick=8)
        a.sprig([(w - 400, -60), (w - 420, 120), (w - 560, 280)], '#eaf1e8', 160, 6, .4, 48, thick=7)
    d.art('Leaves', leaves, 0, seed=3)
    d.art('Mark', lambda a: (disc(a, 190, 200, 70, green), a.leaf(190, 250, -90, 104, '#ffffff', .5, 0)), 0)
    d.ink('Your Practice', GLOOCK, 70, ink, 296, 158, 'left')
    d.ink('CARE, WITHOUT THE WAITING ROOM MUSIC', SANS, 24, green, 300, 236, 'left', letters=.14)
    d.ink('1 March 2027', GROT_TEXT, 34, ink, 124, 480, 'left')
    d.ink('Dear Maria,', EDIT, 90, ink, 120, 610, 'left')
    d.ink('This is where your letter begins. Write it the way you would say it, then take\nout half of the words. People read letters standing up, with their coat on.\n\n'
          'The second paragraph says what you need, and by when. If there is a number,\nit goes here, where it can be found again next week.\n\n'
          'And the last one is short. It says thank you, and means it.', GROT_TEXT, 34, ink, 124, 790, 'left', spacing=.34, maxw=w - 248)
    d.ink('Warmly,', GROT_TEXT, 34, ink, 124, 1460, 'left')
    d.ink('Your Name', COPPER, 150, green, 124, 1540, 'left')
    for i, (kind, text) in enumerate((('phone', '0700 000 000'), ('mail', 'hello@yourwebsite.com'), ('pin', '12 Main Street'))):
        x = 124 + i * 500
        d.art('Sign', lambda a, kind=kind, x=x: icon(a, kind, x + 20, 2200, 20, green), 0)
        d.ink(text, GROT_TEXT, 30, ink, x + 62, 2200, 'left', 'middle')
    d.save('document', 'letterhead', 200)


# ---- news ----

@design
def company_newsletter():
    d = Board(PAGE_A4, '#f4f1ea')
    w, h = PAGE_A4
    ink, blue, yellow = '#14203a', '#2f5bff', '#ffd23f'
    d.rect(0, 0, w, 470, blue, 'Head')
    d.ink('The Hallway', GLOOCK, 250, '#ffffff', 90, 90, 'left', fit=1180)
    d.ink('What everybody already knows, but with pictures', GROT_TEXT, 38, '#ffffff', 96, 380, 'left')
    d.art('Seal', lambda a: a.path(burst_path(w - 210, 230, 18, 118, 138), yellow), 0)
    d.ink('MARCH\n2027', SAIRA, 58, ink, w - 210, 230, v='middle', spacing=-.16)
    d.picture('month-in-photos-5', 90, 560, 920, 700, focus=(.5, .4))
    d.ink('We moved, and\nonly lost one plant', GLOOCK, 92, ink, 90, 1310, 'left', spacing=-.06)
    body = 'The new office has windows on both\nsides, which means twice as many\nplaces to look out of during calls.\nThe kitchen is bigger. The fridge has\nrules now. Please read the rules.'
    d.ink(body, GROT_TEXT, 42, ink, 92, 1545, 'left', spacing=.1)
    d.ink('The plant was found on the third\nfloor and is doing well. It has been\npromoted to reception, and is said\nto be very good with visitors.', GROT_TEXT, 42, ink, 92, 1900, 'left', spacing=.1)
    x = 1080
    d.rect(x, 560, w - x - 90, 620, yellow, 'Dates', 26)
    d.ink('Dates', GLOOCK, 76, ink, x + 44, 606, 'left')
    for i, (day, what) in enumerate((('4', 'Cake, no reason'), ('12', 'Fire drill, a surprise'), ('19', 'Team lunch'), ('30', 'Cake, with a reason'))):
        y = 760 + i * 102
        d.ink(day, ANTON, 62, blue, x + 90, y, 'center', 'middle')
        d.ink(what, GROT, 31, ink, x + 150, y, 'left', 'middle', maxw=320)
    d.picture('versus-2', x, 1230, 220, 220, 'ellipse')
    d.ink('Hello, Irina!', GLOOCK, 56, ink, x + 250, 1276, 'left', maxw=230)
    d.ink('New in design,\nold in crosswords', GROT_TEXT, 29, ink, x + 250, 1350, 'left', maxw=230, spacing=.04)
    d.rect(x, 1510, w - x - 90, 590, ink, 'Number', 26)
    d.ink('214', ANTON, 260, yellow, x + (w - x - 90) / 2, 1570, tall=230)
    d.ink('coffees were made\nlast Tuesday. We are\nlooking into it.', GROT, 38, '#ffffff', x + (w - x - 90) / 2, 1870, spacing=.02)
    d.rule(w / 2, 2180, w - 180, ink, 3)
    d.ink('Send us your news, your photos and your lost umbrellas: news@yourwebsite.com', GROT_TEXT, 30, ink, w / 2, 2220, maxw=w - 180)
    d.save('document', 'newsletter', 200)


@design
def media_kit():
    d = Board(PAGE_A4, '#f7e9e1')
    w, h = PAGE_A4
    ink, rose = '#2b1a1a', '#e5573f'
    d.picture('cv-green-1', 0, 0, 880, 1080, focus=(.5, .5))
    d.rect(880, 0, w - 880, 1080, rose, 'Panel')
    d.ink('Hi, I am', EDIT_IT, 120, '#fff4ec', 950, 120, 'left')
    d.ink('YOUR\nNAME', ANTON, 250, '#fff4ec', 950, 285, 'left', spacing=-.36)
    d.ink('I cook small dinners on the\ninternet, for people who own\none good pan.', GROT_TEXT, 38, '#fff4ec', 954, 890, 'left', spacing=.0)
    for i, (number, what) in enumerate((('48K', 'followers'), ('1.2M', 'views a month'), ('9%', 'write back'))):
        x = 90 + i * 505
        d.ink(number, ANTON, 190, ink, x, 1180, 'left')
        d.ink(what, EDIT_IT, 66, rose, x + 4, 1370, 'left')
    d.rule(w / 2, 1480, w - 180, ink, 3)
    d.ink('What we can do together', EDIT, 84, ink, 90, 1530, 'left')
    for i, (what, price) in enumerate((('One post, with a real story', '300 €'), ('Three stories in one evening', '180 €'), ('A video, and I wash the dishes', '650 €'))):
        y = 1706 + i * 96
        d.ink(what, GROT_TEXT, 38, ink, 92, y, 'left', 'middle')
        d.ink(price, GROT, 42, rose, 920, y, 'right', 'middle')
    for i, name in enumerate(('pasta-thursday-1', 'month-in-photos-8')):
        x = 1010 + i * 290
        d.art('Plate', lambda a, x=x: box(a, x, 1560, 264, 430, '#fff8f2', 20), 0)
        d.picture('month-in-photos-6' if i == 0 else name, x, 1560, 264, 430, 20)
    d.rect(0, 2120, w, 220, ink, 'Foot')
    d.ink('hello@yourwebsite.com', GROT, 54, '#f7e9e1', 90, 2230, 'left', 'middle')
    d.ink('@yourname', GROT, 54, rose, w - 90, 2230, 'right', 'middle')
    d.save('document', 'media-kit', 200)


# ---- covers of reports ----

@design
def proposal_cover():
    d = Board(PAGE_A4, '#eef0f2')
    w, h = PAGE_A4
    ink, orange = '#14171c', '#ff5a1f'
    d.picture('big-plan-1', 520, 0, w - 520, 1420, focus=(.4, .5), gray=True)
    d.rect(520, 1420, w - 520, 26, orange, 'Line')
    d.ink('Project', GROT, 300, ink, 100, 1530, 'left', letters=-.04)
    d.ink('proposal', GROT, 300, orange, 100, 1790, 'left', letters=-.04)
    d.ink('YOUR\nSTUDIO', GROT, 64, ink, 100, 110, 'left', spacing=-.16)
    for i, (title, text) in enumerate((('For', 'The Nice Client'), ('By', 'Your Name'), ('Date', '1 March 2027'))):
        d.ink(title, GROT_TEXT, 32, orange, 100, 560 + i * 170, 'left')
        d.ink(text, GROT, 40, ink, 100, 610 + i * 170, 'left', maxw=380)
    d.ink('Twelve pages. The price is on page eleven, we know you will look there first.', GROT_TEXT, 33, ink, 104, 2190, 'left', maxw=w - 200)
    d.save('document', 'proposal', 200)


@design
def annual_report():
    d = Board(PAGE_A4, '#0f3d3a')
    w, h = PAGE_A4
    cream, lime, coral = '#f4efe0', '#c8f169', '#ff8362'

    def shapes(a):
        s = w / 4
        y = 760
        box(a, 0, y, w, 4 * s + 40, '#12504b')
        for i, (kind, c) in enumerate((('q', lime), ('c', coral), ('b', '#2c7d73'), ('h', cream), ('b', '#2c7d73'), ('q2', cream), ('h', coral), ('c', lime), ('c', cream), ('b', coral), ('q', '#2c7d73'), ('l', lime))):
            x, yy = (i % 4) * s, y + (i // 4) * s
            if kind == 'c':
                disc(a, x + s / 2, yy + s / 2, s / 2, c)
            elif kind == 'b':
                n = 4
                for k in range(n):
                    bar = s * (.34 + .22 * k) if i != 9 else s * (1 - .2 * k)
                    box(a, x + k * s / n + 8, yy + s - bar, s / n - 16, bar, c)
            elif kind == 'h':
                a.path('M%.1f %.1fa%.1f %.1f 0 0 1 %.1f 0Z' % (x, yy + s, s / 2, s / 2, s), c)
                a.path('M%.1f %.1fa%.1f %.1f 0 0 1 %.1f 0Z' % (x, yy + s / 2, s / 2, s / 2, s), c, opacity=.6)
            elif kind == 'q':
                a.path('M%.1f %.1fv%.1fh%.1fa%.1f %.1f 0 0 0 -%.1f -%.1fZ' % (x, yy, s, s, s, s, s, s), c)
            elif kind == 'q2':
                a.path('M%.1f %.1fv%.1fh-%.1fa%.1f %.1f 0 0 1 %.1f -%.1fZ' % (x + s, yy, s, s, s, s, s, s), c)
            else:
                stroke(a, [(x + 20, yy + s - 30), (x + s * .34, yy + s * .5), (x + s * .6, yy + s * .68), (x + s - 30, yy + 50)], c, 26, soft=False)
                disc(a, x + s - 40, yy + 60, 36, c)
    d.art('Shapes', shapes, 0)
    d.ink('The year', EDIT, 300, cream, 100, 130, 'left')
    d.ink('in numbers', EDIT_IT, 300, lime, 100, 400, 'left', fit=1290)
    d.ink('ANNUAL REPORT 2027', GROT, 48, cream, 104, 2180, 'left', 'middle')
    d.ink('YOUR COMPANY', GROT, 48, cream, w - 104, 2180, 'right', 'middle')
    d.save('document', 'annual-report', 200)


# ---- infographics ----

@design
def coffee_steps():
    d = Board(TALL, '#f9e7cd')
    w, h = TALL
    ink, red, teal = '#36190f', '#dd4b2c', '#14605e'
    d.ink('How coffee', SOFT, 150, ink, w / 2, 90, maxw=920)
    d.ink('happens', SURF, 230, red, w / 2, 250)
    rows = (('Wake up', 'This is the hardest step.\nMost people fail here.', '#f2b441'), ('Boil the water', 'Look out of the window\nwhile you wait.', teal), ('Grind', 'Loudly. Everybody else\nshould be up too.', red), ('Pour', 'In circles, as if you had\nstudied it.', '#f2b441'), ('Do not talk', 'For at least one cup.', teal))

    def way(a):
        x0, x1, y, step = 270, w - 270, 760, 380
        pts = 'M%d %d' % (x0, y)
        for i in range(4):
            a_, b_ = (x0, x1) if i % 2 == 0 else (x1, x0)
            pts += 'C%d %d %d %d %d %d' % (a_, y + step * .62, b_, y + step * .38, b_, y + step)
            y += step
        a.path(pts, 'none', '#e9c99b', 46)
        a.path(pts, 'none', '#fff6e6', 8, dash='2 26')
        for i, (_, _, c) in enumerate(rows):
            x, y = (x0 if i % 2 == 0 else x1), 760 + i * step
            disc(a, x, y, 158, '#fff6e6')
            disc(a, x, y, 138, c)
            if i == 0:
                disc(a, x, y + 6, 66, '#fff6e6')
                disc(a, x, y + 6, 54, 'none', ink, 7)
                for s in (-1, 1):
                    disc(a, x + s * 48, y - 60, 24, ink)
                    stroke(a, [(x + s * 40, y + 56), (x + s * 56, y + 82)], ink, 12)
                stroke(a, [(x, y - 30), (x, y + 6), (x + 24, y + 20)], ink, 8, soft=False)
            elif i == 1:
                a.path('M%.1f %.1fh120l20 110h-160Z' % (x - 64, y - 30), '#fff6e6')
                a.path('M%.1f %.1fa60 46 0 0 1 120 0' % (x - 64, y - 30), 'none', '#fff6e6', 13)
                a.path('M%.1f %.1fq-44 -4 -58 -66' % (x - 70, y + 50), 'none', '#fff6e6', 19)
                disc(a, x - 4, y - 38, 12, '#fff6e6')
            elif i == 2:
                box(a, x - 52, y - 10, 104, 96, '#fff6e6', 10)
                a.path('M%.1f %.1fh120l-26 56h-68Z' % (x - 60, y - 66), '#fff6e6')
                stroke(a, [(x, y - 64), (x, y - 94), (x + 66, y - 94)], '#fff6e6', 12, soft=False)
                disc(a, x + 70, y - 94, 14, '#fff6e6')
                disc(a, x, y + 38, 15, c)
            elif i == 3:
                a.path('M%.1f %.1fh116l-44 74h-28Z' % (x - 58, y - 70), '#fff6e6')
                box(a, x - 13, y, 26, 18, '#fff6e6')
                a.path('M%.1f %.1fh88l12 60q0 12 -12 12h-88q-12 0 -12 -12Z' % (x - 44, y + 22), '#fff6e6')
                box(a, x - 47, y + 62, 94, 26, ink, 8)
            else:
                mug(a, x - 8, y + 12, 62, '#fff6e6', ink)
    d.art('Steps', way, 0)
    for i, (title, text, c) in enumerate(rows):
        left = i % 2 == 0
        x, y = (480, 760 + i * 380) if left else (w - 480, 760 + i * 380)
        d.ink(title, SOFT, 76, ink, x, y - 78, 'left' if left else 'right', maxw=530)
        d.ink(text, GROT_TEXT, 37, ink, x, y + 22, 'left' if left else 'right', spacing=.04, maxw=500)
    d.ink('yourcoffeeshop.com', GROT, 44, red, w / 2, 2570)
    d.save('document', 'coffee-steps')


@design
def week_in_numbers():
    d = Board(TALL, '#13162b')
    w, h = TALL
    cream, pink, lime, blue = '#f6f1e4', '#ff7bbd', '#c9f560', '#6b8cff'

    def charts(a):
        # how the day goes: a ring of three parts
        x, y, r = 300, 830, 190
        t = -90
        for part, c in ((33, blue), (41, pink), (26, lime)):
            p, q = polar(x, y, t + 3, r), polar(x, y, t + part * 3.6 - 3, r)
            a.path('M%.1f %.1fA%d %d 0 %d 1 %.1f %.1f' % (*p, r, r, part > 50, *q), 'none', c, 74, cap='butt')
            t += part * 3.6
        # bars of the week
        for i, v in enumerate((.45, .6, .52, .8, 1, .3, .16)):
            bx = 90 + i * 130
            box(a, bx, 1700 - 330 * v, 100, 330 * v, lime if i == 4 else '#2d3460', 16)
        # ten people
        for i in range(10):
            px, c = 120 + i * 93, pink if i < 7 else '#2d3460'
            disc(a, px, 2145, 25, c)
            a.path('M%.1f 2265v-46a34 34 0 0 1 68 0v46Z' % (px - 34), c)
        for y in (560, 1120, 1880):
            a.path('M80 %dH1000' % y, 'none', '#2d3460', 4)
    d.art('Charts', charts, 0)
    d.ink('ONE WEEK', ANTON, 300, cream, 80, 100, 'left', fit=920)
    d.ink('at our office, honestly', EDIT_IT, 108, pink, 80, 400, 'left')
    for i, (text, c) in enumerate((('33%  meetings', blue), ('41%  actual work', pink), ('26%  finding the\n          right file', lime))):
        d.ink(text, GROT, 46, c, 590, 690 + i * 100, 'left', spacing=-.06)
    d.ink('Cups of coffee', GROT, 62, cream, 80, 1180, 'left')
    d.ink('38', ANTON, 90, lime, 660, 1262, 'center')
    for i, day in enumerate(('MON', 'TUE', 'WED', 'THU', 'FRI', 'SAT', 'SUN')):
        d.ink(day, SAIRA, 40, cream, 140 + i * 130, 1740)
    d.ink('7 of 10 people', GROT, 62, pink, 80, 1940, 'left')
    d.ink('say they like Mondays. We asked on a Friday.', GROT_TEXT, 38, cream, 80, 2026, 'left', maxw=920)
    d.ink('0', ANTON, 290, lime, 80, 2340, 'left', tall=210)
    d.ink('printers were hurt\nthis week. A record.', EDIT_IT, 92, cream, 270, 2352, 'left', spacing=-.1)
    d.save('document', 'week-in-numbers')


@design
def timeline_story():
    d = Board(SLIDE, '#fff2dd')
    w, h = SLIDE
    ink, orange, teal = '#2a1c14', '#f0632a', '#15716d'
    stops = (('2016', 'One oven,\ntwo friends', 'bear'), ('2018', 'First queue\nout the door', ''), ('2021', 'We learned\nto deliver', ''), ('2024', 'Second shop,\nsame recipe', ''), ('2027', 'You are\nreading this', ''))

    def line(a):
        a.path('M-40 640C200 540 330 740 560 650S900 520 1130 640S1560 760 1960 560', 'none', teal, 20)
        for i, (x, y) in enumerate(((200, 614), (580, 642), (960, 594), (1340, 692), (1720, 658))):
            disc(a, x, y, 58, '#fff2dd')
            disc(a, x, y, 46, orange)
            disc(a, x, y, 16, '#fff2dd')
            up = i % 2 == 0
            stroke(a, [(x, y - 58), (x, y - 120)] if up else [(x, y + 58), (x, y + 120)], ink, 5)
    d.art('Line', line, 0)
    d.ink('Ten years of bread', SOFT, 130, ink, 110, 90, 'left')
    for i, ((x, y), (year, text, _)) in enumerate(zip(((200, 614), (580, 642), (960, 594), (1340, 692), (1720, 658)), stops)):
        if i % 2 == 0:
            d.ink(text, GROT_TEXT, 36, ink, x, y - 136, v='foot', spacing=.02)
            d.ink(year, ANTON, 84, orange, x, y - 244, v='foot')
        else:
            d.ink(year, ANTON, 84, orange, x, y + 140)
            d.ink(text, GROT_TEXT, 36, ink, x, y + 246, spacing=.02)
    d.save('presentation', 'timeline')


# ---- flyers ----

@design
def guitar_lessons():
    d = Board(PAGE_A4, '#ffcf3f')
    w, h = PAGE_A4
    ink, red = '#1c1512', '#e03a22'
    d.grain(.04)
    # the photo ends at the neck, so that is behind the word
    d.place('unplugged-1', 930, 480, 660, shadow=(12, 26, '#7a5200', 30, .45))
    d.ink('GUITAR', ANTON, 700, red, w / 2, 110, fit=w - 180)
    d.ink('lessons', SURF, 300, ink, 100, 620, 'left')
    d.ink('For beginners, for\npeople who stopped\nin 1998, and for dads.', GROT, 64, ink, 104, 1060, 'left', spacing=.02)
    d.art('Seal', lambda a: a.path(burst_path(330, 1530, 20, 178, 206), red), 0)
    d.ink('first hour\nFREE', GROT, 62, '#ffffff', 330, 1530, v='middle', spacing=-.08)
    d.art('Strips', lambda a: (box(a, 0, 1830, w, h - 1830, '#fffaf0'), a.path('M0 1830H%d' % w, 'none', ink, 5), a.path(''.join('M%.1f 1830V%d' % (i * w / 8, h) for i in range(1, 8)), 'none', ink, 4, dash='18 14')), 0)
    for i in range(8):
        layer = d.words('Guitar, Your Name\n0700 000 000', GROT, 44, ink, w / 2, 900, spacing=0)
        layer = layer.transform_rotate(math.radians(-90), True, 0, 0)
        layer.set_offsets(int((i + .5) * w / 8 - layer.get_width() / 2), int((1830 + h) / 2 - layer.get_height() / 2))
    d.save('poster', 'guitar-lessons', 200)


@design
def cleaning_flyer():
    d = Board(PAGE_A4, '#bfe7f5')
    w, h = PAGE_A4
    blue, yellow = '#123a7c', '#ffd93b'

    def bubbles(a):
        r = a.r
        for i in range(44):
            x, y, s = r.uniform(0, w), r.uniform(0, 1500), r.choice((26, 40, 60, 90, 130))
            disc(a, x, y, s, '#ffffff', opacity=.34)
            disc(a, x - s * .34, y - s * .36, s * .2, '#ffffff', opacity=.9)
        # a bucket, a sponge and a spray bottle
        box(a, 0, 1700, w, 700, blue)
        a.path('M560 1200H1100L1040 1700H620Z', '#ff6a4d')
        a.path('M560 1200H1100L1094 1250H566Z', '#ff8b72')
        a.path('M590 1200a240 210 0 0 1 480 0', 'none', blue, 16)
        for x, y, s in ((620, 1180, 76), (730, 1140, 96), (860, 1120, 112), (980, 1146, 90), (1060, 1186, 64), (790, 1190, 90), (930, 1196, 86)):
            disc(a, x, y, s, '#ffffff')
            disc(a, x - s * .3, y - s * .34, s * .18, '#dff3fa')
        box(a, 1160, 1560, 330, 140, yellow, 34)
        box(a, 1160, 1646, 330, 54, '#4cbf7a', 20)
        for x, y, s in ((1220, 1600, 13), (1300, 1590, 18), (1390, 1612, 12), (1440, 1586, 10)):
            disc(a, x, y, s, dark(yellow, .16))
        a.path('M230 1700V1390q0 -60 60 -90V1230h110v70q60 30 60 90v310Z', '#ffffff')
        box(a, 246, 1450, 198, 160, '#4cbf7a', 12)
        a.path('M280 1230V1150H220V1100H430Q470 1120 460 1170L400 1180V1230Z', blue)
        twinkle(a, 345, 1530, 60, '#ffffff', .2)
    d.art('Things', bubbles, 0, seed=12)
    d.ink('We clean.', SOFT, 330, blue, w / 2, 130, fit=w - 240)
    d.ink('You nap.', SURF, 320, '#ff5a3c', w / 2, 480, fit=1080)
    for i, text in enumerate(('Homes', 'Offices', 'Windows', 'After parties')):
        x, y = 140 + (i % 2) * 560, 1800 + (i // 2) * 120
        d.art('Check', lambda a, x=x, y=y: (disc(a, x + 30, y, 36, yellow), icon(a, 'check', x + 30, y, 22, blue)), 0)
        d.ink(text, GROT, 58, '#ffffff', x + 94, y, 'left', 'middle')
    d.ink('from', EDIT_IT, 70, '#ffffff', 1290, 1752, 'left')
    d.ink('15 €', ANTON, 210, yellow, 1390, 1830, tall=150)
    d.rect(110, 2070, w - 220, 170, yellow, 'Button', 85)
    d.ink('Call 0700 000 000', GROT, 92, blue, w / 2, 2155, v='middle')
    d.save('poster', 'we-clean', 200)


@design
def home_for_sale():
    d = Board(PAGE_A4, '#f5f1e8')
    w, h = PAGE_A4
    ink, green = '#17221d', '#2c5f47'
    d.picture('just-listed-1', 0, 0, w, 1120, focus=(.5, .6))
    d.rect(90, 940, 1020, 360, green, 'Sign')
    d.ink('The bright one', EDIT, 170, '#f5f1e8', 140, 985, 'left', maxw=920)
    d.ink('on Hill Road', EDIT_IT, 104, '#bfe0c6', 144, 1160, 'left')
    d.ink('185.000 €', GROT, 82, ink, w - 90, 1185, 'right', maxw=420)
    for i, (kind, text) in enumerate((('bed', '3 bedrooms'), ('bath', '2 baths'), ('area', '96 m²'), ('car', '1 garage'))):
        x = 90 + i * 380
        d.art('Sign', lambda a, kind=kind, x=x: icon(a, kind, x + 42, 1400, 40, green, '#f5f1e8'), 0)
        d.ink(text, GROT, 38, ink, x + 104, 1400, 'left', 'middle', maxw=250)
    for i, name in enumerate(('smallroom', 'brightroom', 'new-post-1')):
        d.picture(name, 90 + i * 500, 1510, 474, 360)
    d.ink('Morning sun in the kitchen, evening sun on the balcony, and a\nneighbor who brings soup. The elevator is new. The soup is old.', GROT_TEXT, 40, ink, 90, 1930, 'left', spacing=.1)
    d.picture('weekend-sale-1', 90, 2090, 170, 170, 'ellipse', focus=(.5, .1))
    d.ink('Your Name', GROT, 52, ink, 300, 2112, 'left')
    d.ink('Shows homes, tells the truth', GROT_TEXT, 36, green, 300, 2182, 'left')
    d.ink('0700 000 000', GROT, 78, green, w - 90, 2175, 'right', 'middle')
    d.save('poster', 'home-for-sale', 200)


# ---- slides ----

@design
def team_slide():
    d = Board(SLIDE, '#f3eee5')
    w, h = SLIDE
    ink, red = '#1a1718', '#ec4b2b'
    d.ink('The people', GROT, 150, ink, 100, 90, 'left', letters=-.04)
    d.ink('who answer your emails', EDIT_IT, 100, red, 100, 250, 'left')
    for i, (photo, name, what, c, f) in enumerate((('versus-1', 'Andrei', 'Numbers and number jokes', '#ffb84d', (.5, .5)), ('cv-green-1', 'Ioana', 'Design, strong opinions', '#8ec5ff', (.5, .5)), ('weekend-sale-1', 'Daniel', 'Talks to clients, likes it', '#9fdcae', (.5, 0)), ('new-episode-1', 'Mara', 'Knows where everything is', '#ffa8c5', (.5, .4)))):
        x = 100 + i * 440
        d.art('Back', lambda a, x=x, c=c: a.path(arch(x, 430, 400, 440), c), 0)
        d.picture(photo, x + 22, 452, 356, 418, 'arch', focus=f)
        d.ink(name, GROT, 52, ink, x, 902, 'left')
        d.ink(what, GROT_TEXT, 29, ink, x, 966, 'left', maxw=400)
    d.save('presentation', 'team')


@design
def agenda_slide():
    d = Board(SLIDE, '#3a1d6e')
    w, h = SLIDE
    lilac, yellow = '#d9c6ff', '#ffe04a'

    def shapes(a):
        arcs(a, 1920, 1080, 180, 110, 6, ['#4b2a8a', '#56319c'], 112)
        disc(a, 1690, 210, 120, yellow)
    d.art('Shapes', shapes, 0)
    d.ink('Today', SOFT, 250, '#ffffff', 110, 110, 'left')
    for i, (time, what) in enumerate((('9:00', 'Good morning, where is the coffee'), ('9:30', 'What we said last time'), ('10:15', 'What we did instead'), ('11:00', 'The good idea'), ('11:45', 'Lunch, the better idea'))):
        y = 480 + i * 112
        d.ink(time, ANTON, 62, yellow, 112, y, 'left', 'middle')
        d.ink(what, GROT, 54, '#ffffff', 330, y, 'left', 'middle', maxw=1180)
        if i < 4:
            d.rect(112, y + 55, 1260, 3, '#6a45b5', 'Line')
    d.save('presentation', 'agenda')


@design
def photo_title_slide():
    d = Board(SLIDE, '#101613')
    w, h = SLIDE
    cream = '#f7f3e6'
    d.full('quiet-places-1', (.5, .5))
    d.ink('Into the', EDIT, 260, '#1b3026', 110, 190, 'left')
    d.ink('woods', EDIT_IT, 560, cream, 90, 400, 'left')
    d.rule(w / 2, 950, w - 220, cream, 3)
    d.ink('A presentation with very few words', GROT_TEXT, 40, cream, 112, 985, 'left')
    d.ink('Your Name, 2027', GROT_TEXT, 40, cream, w - 112, 985, 'right')
    d.save('presentation', 'into-the-woods')


@design
def pricing_slide():
    d = Board(SLIDE, '#e9f0ff')
    w, h = SLIDE
    ink, blue = '#121a3a', '#2f5bff'
    d.ink('Pick a size', GROT, 150, ink, w / 2, 80, letters=-.04)
    for i, (name, price, rows, back, text) in enumerate((('Small', '9 €', ('One person', 'Ten projects', 'Answers in a day'), '#ffffff', ink), ('Medium', '19 €', ('Up to five people', 'No limits', 'Answers in an hour', 'A nice sticker'), blue, '#ffffff'), ('Large', '49 €', ('The whole office', 'No limits at all', 'We pick up the phone'), '#ffffff', ink))):
        big = i == 1
        x, y, ww, hh = 120 + i * 580, 340 - 50 * big, 520, 620 + 90 * big
        d.art('Card', lambda a, x=x, y=y, ww=ww, hh=hh, back=back: (shade(a, x, y, ww, hh, 40, 18, .1), box(a, x, y, ww, hh, back, 40)), 0)
        d.ink(name, GROT, 50, '#ffe04a' if big else blue, x + 54, y + 56, 'left')
        d.ink(price, GROT, 150, text, x + 50, y + 132, 'left', letters=-.04)
        d.ink('a month', GROT_TEXT, 34, text, x + 54, y + 268, 'left')
        for k, row in enumerate(rows):
            yy = y + 372 + k * 72
            d.art('Check', lambda a, x=x, yy=yy, big=big: icon(a, 'check', x + 72, yy, 18, '#ffe04a' if big else blue), 0)
            d.ink(row, GROT_TEXT, 36, text, x + 112, yy, 'left', 'middle', maxw=370)
    d.save('presentation', 'pricing')
