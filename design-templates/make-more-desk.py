# More papers for work, planners and calendars, diplomas and degrees. make-more-templates.py reads this file after the older ones,
# whose helpers it uses.
"""exports: the designs marked with @design
used_by: make-more-templates.py
related: make-more-nursery.py has table(), heads(), field() and tick(), make-more-diplomas.py has signed(), foil() and lace(),
         make-more-home.py has month_grid()
rules:   the words are Romanian. Names, firms and schools are invented, the degrees are for ceremonies and no official forms. The sums
         of the offer are right, count them again after a change. A4 at 200 dpi, nothing smaller than 30
agent:   claude-opus-5-6 | anthropic | 2027-01-02 | templates for every category | created
"""

LUNI = ('ianuarie', 'februarie', 'martie', 'aprilie', 'mai', 'iunie', 'iulie', 'august', 'septembrie', 'octombrie', 'noiembrie', 'decembrie')
ZILE = ('L', 'M', 'M', 'J', 'V', 'S', 'D')


def month_of(d, year, month, x, y, w, row, size, ink, soft, sunday):
    """A month with Romanian days, one text for each week, so that a small year stays light"""
    step = w / 7
    for i, name in enumerate(ZILE):
        d.ink(name, GROT, size * .86, sunday if i == 6 else soft, x + step * (i + .5), y, v='middle')
    for j, week in enumerate(calendar.Calendar(0).monthdayscalendar(year, month)):
        for i, day in enumerate(week):
            if day:
                d.ink(str(day), GROT_TEXT, size, sunday if i == 6 else ink, x + step * (i + .5), y + row * (j + 1), v='middle')


# ---- work ----

@design
def cv_sidebar():
    d = Board(PAGE_A4, '#ffffff')
    navy, ink, coral, pale = '#22304f', '#262b36', '#e8745a', '#f3f4f8'

    def side(a):
        box(a, 0, 0, PW, 560, pale)
        box(a, 0, 0, 560, PH, navy)
        for y, k in ((770, 'phone'), (850, 'mail'), (930, 'pin')):
            icon(a, k, 112, y, 20, coral, navy)
        for i, v in enumerate((1, .8, .5)):
            box(a, 90, 1640 + i * 110, 380, 12, '#3b4b70', 6)
            box(a, 90, 1640 + i * 110, 380 * v, 12, coral, 6)
        box(a, 650, 760, 4, 860, '#d8dce6')
        for y in (790, 1080, 1370):
            disc(a, 652, y, 15, '#ffffff', coral, 7)
    d.art('Side', side, 0)
    d.picture('cv-green-1', 90, 110, 380, 460, 190, (10, '#ffffff'), focus=(.5, .3))
    d.ink('Contact', GLOOCK, 50, '#ffffff', 90, 660, 'left')
    for y, t in ((770, '0700 000 501'), (850, 'nume@exemplu.ro'), (930, 'Timișoara')):
        d.ink(t, GROT_TEXT, 36, '#e6e9f2', 156, y, 'left', 'middle', maxw=330)
    d.ink('Ce știu bine', GLOOCK, 50, '#ffffff', 90, 1030, 'left')
    d.ink('bugete care se închid\nexplicat cifre oamenilor\nExcel, până la capăt\nnegociere fără scandal\norganizarea echipei', GROT_TEXT, 35, '#e6e9f2', 90, 1120, 'left', spacing=.34, maxw=390)
    d.ink('Limbi', GLOOCK, 50, '#ffffff', 90, 1490, 'left')
    for i, t in enumerate(('română', 'engleză', 'germană')):
        d.ink(t, GROT_TEXT, 34, '#e6e9f2', 90, 1606 + i * 110, 'left', 'middle')
    d.ink('Când nu lucrez', GLOOCK, 50, '#ffffff', 90, 1990, 'left')
    d.ink('drumeții, pâine de casă,\nșah cu tata', GROT_TEXT, 35, '#e6e9f2', 90, 2080, 'left', spacing=.3, maxw=390)
    d.ink('Ilinca\nDrăgan', GLOOCK, 170, navy, 650, 90, 'left', spacing=-.2, maxw=900)
    d.ink('ANALISTĂ FINANCIARĂ', GROT, 42, coral, 656, 440, 'left', letters=.08)
    d.ink('Experiență', GLOOCK, 64, navy, 650, 630, 'left')
    for y, role, place_, text in ((790, 'Analistă financiară senior', 'Grup Nordica  ·  2023 – prezent', 'Conduc raportarea pentru patru fabrici.\nAm scurtat închiderea de lună de la 9 la 4 zile.'), (1080, 'Analistă financiară', 'Banca Cetății  ·  2019 – 2023', 'Modele de buget pentru 30 de sucursale și un\nraport pe care directorii chiar îl citesc.'), (1370, 'Economistă, debut', 'Cofetăria Miraj  ·  2017 – 2019', 'Facturi, stocuri, salarii și mult ecler.')):
        d.ink(role, GROT, 44, ink, 706, y, 'left', 'middle', maxw=850)
        d.ink(place_, GROT_TEXT, 34, coral, 706, y + 50, 'left', 'middle', maxw=850)
        d.ink(text, GROT_TEXT, 35, '#525a6b', 706, y + 90, 'left', spacing=.24, maxw=850)
    d.ink('Studii', GLOOCK, 64, navy, 650, 1680, 'left')
    for y, a_, b in ((1800, 'Master în contabilitate și audit', 'Universitatea din Văleni  ·  2019'), (1920, 'Licență în finanțe și bănci', 'Universitatea din Văleni  ·  2017')):
        d.ink(a_, GROT, 42, ink, 652, y, 'left', 'middle', maxw=900)
        d.ink(b, GROT_TEXT, 34, coral, 652, y + 48, 'left', 'middle', maxw=900)
    d.ink('Cursuri', GLOOCK, 64, navy, 650, 2040, 'left')
    d.ink('Vizualizarea datelor, 2024  ·  Conducerea echipelor mici, 2025', GROT_TEXT, 35, '#525a6b', 652, 2150, 'left', maxw=900)
    d.save('document', 'cv-sidebar', 200)


@design
def cover_letter():
    d = Board(PAGE_A4, '#fbf8f3')
    ink, green = '#26302c', '#2f6b57'

    def top(a):
        box(a, 0, 0, PW, 420, green)
        for i in range(7):
            disc(a, 1520, 60, 110 + i * 64, 'none', '#ffffff', 4, opacity=.2)
        box(a, 150, 2120, 1354, 3, '#cfd6cf')
    d.art('Head', top, 0)
    d.ink('Radu Anghelescu', GLOOCK, 140, '#ffffff', 146, 110, 'left', maxw=1250)
    d.ink('inginer de drumuri  ·  0700 000 502  ·  radu@exemplu.ro', GROT_TEXT, 38, '#d5e8de', 150, 300, 'left')
    d.ink('Brașov, 12 martie 2027', GROT_TEXT, 36, '#6d7a73', 1504, 500, 'right')
    d.ink('Către: Ana Cernea, Drumuri și Poduri Carpați', GROT, 40, ink, 150, 500, 'left', maxw=920)
    d.ink('Stimată doamnă Cernea,', GLOOCK, 66, green, 150, 640, 'left')
    y = 780
    for t in ('Vă scriu pentru postul de inginer de proiectare, anunțat pe 3 martie. Am opt ani de drumuri de munte în spate, dintre care trei pe șantierul de la Valea Rece, unde iarna începe în octombrie.',
              'Acolo am refăcut proiectul unui viaduct după ce terenul s-a dovedit altfel decât în hărți. L-am predat la timp, iar costul a rămas sub buget cu șase la sută. De atunci merg întâi pe teren și abia apoi deschid calculatorul.',
              'Mă atrage proiectul dumneavoastră pentru drumurile comunale. Am crescut într-un sat la care se ajungea greu și știu ce înseamnă un drum bun pentru o ambulanță sau pentru un autobuz școlar.',
              'Vă stau la dispoziție pentru o discuție, oricând după ora 16. Aduc și caietul cu schițe.'):
        d.ink(wrap(t, 72), GROT_TEXT, 39, ink, 150, y, 'left', spacing=.34, maxw=1354)
        y = d.last[3] + 58
    d.ink('Cu respect,', GROT_TEXT, 39, ink, 150, y + 10, 'left')
    d.ink('Radu Anghelescu', VIBES, 130, green, 146, y + 76, 'left')
    d.ink('Anexe: CV, lista proiectelor, două recomandări', GROT_TEXT, 34, '#6d7a73', 150, 2160, 'left')
    d.save('document', 'cover-letter', 200)


@design
def price_offer():
    d = Board(PAGE_A4, '#ffffff')
    ink, blue, yellow, pale = '#18202e', '#2b4bd8', '#ffc93c', '#eef1fb'
    widths = (760, 190, 190, 214)
    rows = (('Zugrăvit living și hol', '64 mp', '28', '1 792'), ('Parchet stejar, montat', '42 mp', '145', '6 090'), ('Plinte și praguri', '48 m', '22', '1 056'), ('Gresie în baie', '9 mp', '120', '1 080'), ('Transport și curățenie', '1', '450', '450'))

    def page(a):
        box(a, 0, 0, PW, 620, blue)
        poly(a, [(1130, 0), (PW, 0), (PW, 620), (870, 620)], yellow)
        box(a, 0, 620, PW, 16, ink)
        table(a, 150, 1000, widths, 5, 104, '#d6dcf0', ink, 96, stripe=pale)
        box(a, 840, 1660, 664, 130, yellow, 20)
        for i in range(3):
            disc(a, 180, 1936 + i * 74, 22, blue)
            stroke(a, [(170, 1936 + i * 74), (178, 1944 + i * 74), (191, 1927 + i * 74)], '#ffffff', 6, soft=False)
    d.art('Page', page, 0)
    d.ink('Ofertă', GROT, 230, '#ffffff', 138, 120, 'left')
    d.ink('de preț', GROT, 100, '#ffffff', 148, 380, 'left')
    d.ink('NR. 027', GROT, 76, ink, 1504, 130, 'right')
    d.ink('5 aprilie 2027\nvalabilă 30 de zile', GROT_TEXT, 40, ink, 1504, 230, 'right', spacing=.14)
    d.ink('Casa Renovată', GROT, 54, ink, 1504, 490, 'right')
    d.ink('Pentru', GROT_TEXT, 36, blue, 150, 700, 'left')
    d.ink('Familia Oprea', GROT, 62, ink, 150, 750, 'left')
    d.ink('apartament, strada Plopilor 9, Arad', GROT_TEXT, 40, '#59637a', 150, 842, 'left')
    d.ink('Lucrarea', GROT_TEXT, 36, blue, 1504, 700, 'right')
    d.ink('3 săptămâni', GROT, 62, ink, 1504, 750, 'right')
    d.ink('începem pe 3 mai', GROT_TEXT, 40, '#59637a', 1504, 842, 'right')
    d.ink('Ce facem', GROT, 38, '#ffffff', 180, 1048, 'left', 'middle')
    heads(d, 910, 1000, widths[1:], 96, ('Cantitate', 'Preț, lei', 'Total, lei'), GROT, 34, '#ffffff')
    for i, r in enumerate(rows):
        y = 1096 + i * 104
        d.ink(r[0], GROT, 40, ink, 180, y + 52, 'left', 'middle', maxw=720)
        heads(d, 910, y, widths[1:], 104, r[1:], GROT_TEXT, 38, ink)
    d.ink('Total, cu TVA', GROT_TEXT, 42, ink, 880, 1726, 'left', 'middle')
    d.ink('10 468 lei', GROT, 64, ink, 1470, 1726, 'right', 'middle')
    for i, t in enumerate(('avans 30%, restul la predare', 'materialele sunt incluse', 'garanție doi ani, în scris')):
        d.ink(t, GROT_TEXT, 42, ink, 226, 1936 + i * 74, 'left', 'middle')
    d.ink('Gabriel Naghi', VIBES, 110, blue, 1504, 1900, 'right')
    d.ink('0700 000 503  ·  casa@exemplu.ro', GROT_TEXT, 36, ink, 1504, 2060, 'right')
    d.ink('Prețul din ofertă e prețul de la final.', GROT, 42, blue, PX, 2236, v='middle')
    d.save('document', 'price-offer', 200)


@design
def meeting_notes():
    d = Board(PAGE_A4, '#fffdf8')
    ink, plum, pink, line = '#2a2430', '#6c3a6e', '#f4d9e2', '#d9cfd9'

    def page(a):
        box(a, 0, 0, PW, 400, pink)
        box(a, 150, 690, 860, 840, 'none', 24, line, 4)
        for i in range(10):
            box(a, 190, 812 + i * 68, 780, 2, line)
        box(a, 1050, 690, 454, 840, '#f7eef4', 24)
        for i in range(8):
            box(a, 1090, 834 + i * 84, 374, 2, line)
        table(a, 150, 1680, (70, 674, 320, 290), 6, 84, line, plum, 76, back='#ffffff')
        for i in range(6):
            tick(a, 170, 1780 + i * 84, 32, plum)
    d.art('Page', page, 0)
    d.ink('Ședința, pe scurt', GLOOCK, 170, plum, 146, 120, 'left', maxw=1360)
    d.ink('Dacă nu încape pe o pagină, a fost prea lungă.', GARAMOND_IT, 54, ink, 150, 312, 'left')
    field(d, 'Subiect', 150, 510, 860, ink, line)
    field(d, 'Data', 1050, 510, 454, ink, line)
    field(d, 'Cine a fost', 150, 620, 1354, ink, line)
    d.ink('Ce am discutat', GROT, 46, plum, 190, 752, 'left', 'middle')
    d.ink('Ce am hotărât', GROT, 46, plum, 1090, 752, 'left', 'middle')
    d.ink('Cine ce face', GROT, 46, plum, 150, 1620, 'left', 'middle')
    heads(d, 220, 1680, (674, 320, 290), 76, ('ce', 'cine', 'până când'), GROT, 36, '#ffffff')
    d.save('document', 'meeting-notes', 200)


@design
def org_chart():
    d = Board(WIDE_A4, '#f4f6f5')
    ink, green, orange, blue = '#1d2b2a', '#1f7a66', '#ef8445', '#3f6fb5'
    tops = ((AX - 720, 'Producție', green, 'Dan Moraru', ('Turnătorie, 14', 'Asamblare, 22', 'Calitate, 5')), (AX, 'Vânzări', orange, 'Elena Pavel', ('Magazine, 9', 'Export, 4', 'Relația cu clienții, 6')), (AX + 720, 'Birou', blue, 'Sorin Enache', ('Contabilitate, 4', 'Oameni, 3', 'Calculatoare, 2')))

    def chart(a):
        for p in ([(AX, 560), (AX, 680)], [(tops[0][0], 680), (tops[2][0], 680)]):
            stroke(a, p, '#9fb0ad', 8, soft=False)
        for x, _, c, _n, rows in tops:
            stroke(a, [(x, 680), (x, 760)], '#9fb0ad', 8, soft=False)
            stroke(a, [(x - 250, 1000), (x - 250, 1156 + 2 * 150)], light(c, .4), 7, soft=False)
            shade(a, x - 300, 760, 600, 250, 28, 14, .12)
            box(a, x - 300, 760, 600, 250, '#ffffff', 28)
            a.path('M%d 788a28 28 0 0 1 28 -28h544a28 28 0 0 1 28 28v66h-600Z' % (x - 300), c)
            for i in range(len(rows)):
                y = 1096 + i * 150
                stroke(a, [(x - 250, y + 60), (x - 190, y + 60)], light(c, .4), 7, soft=False)
                box(a, x - 190, y, 490, 120, '#ffffff', 22, light(c, .4), 4)
        shade(a, AX - 380, 330, 760, 240, 30, 14, .16)
        box(a, AX - 380, 330, 760, 240, ink, 30)
    d.art('Chart', chart, 0)
    d.ink('Cine cu cine lucrează', GROT, 120, ink, AX, 110, maxw=1900)
    d.ink('Mirela Stanciu', GROT, 78, '#ffffff', AX, 420, v='middle')
    d.ink('director general', GROT_TEXT, 44, '#bcd3cd', AX, 506, v='middle')
    for x, t, c, n, rows in tops:
        d.ink(t, GROT, 54, '#ffffff', x, 808, v='middle')
        d.ink(n, GROT, 54, ink, x, 914, v='middle', maxw=540)
        d.ink('șef de departament', GROT_TEXT, 34, '#6b7b79', x, 970, v='middle')
        for i, r in enumerate(rows):
            d.ink(r, GROT_TEXT, 42, ink, x + 55, 1156 + i * 150, v='middle', maxw=450)
    d.ink('Atelierul de Sobe Făget  ·  72 de oameni, o singură mașină de cafea', GROT_TEXT, 40, '#6b7b79', AX, 1584, v='middle')
    d.save('document', 'org-chart', 200)


@design
def project_plan():
    d = Board(WIDE_A4, '#fbfaf6')
    ink, line = '#23283a', '#dcdfe8'
    rows = (('Întrebări și teren', 0, 2, '#5b7fe8', 'Ana'), ('Schițe', 1.5, 2, '#8a5fd6', 'Vlad'), ('Aprobări', 3, 1.5, '#e85f8a', 'Ioana'), ('Construcție', 4, 5, '#ef8a3c', 'echipa'), ('Probe cu oameni reali', 7.5, 2, '#35a67f', 'Ana'), ('Reparăm ce am greșit', 9, 1.5, '#2f9fb8', 'echipa'), ('Deschiderea', 11, 1, '#d8432c', 'toți'))
    x0, y0, step, high = 690, 480, 129, 138

    def chart(a):
        for i in range(13):
            box(a, x0 + i * step - 1.5, y0 - 76, 3, 76 + 7 * high, line)
        for k in range(3):
            box(a, x0 + k * 4 * step, y0 - 164, 4 * step - 6, 80, ('#dfe6fb', '#f6e3d3', '#d9efe6')[k], 14)
        for i, (_, s, n, c, _w) in enumerate(rows):
            y = y0 + i * high
            box(a, 120, y + high - 2, AW - 240, 3, line)
            box(a, x0 + s * step + 6, y + 28, n * step - 12, high - 56, c, 40)
        u = x0 + 4.5 * step
        stroke(a, [(u, y0 - 20), (u, y0 + 7 * high)], '#d8432c', 5, 1, '4 16', soft=False)
        disc(a, u, y0 - 20, 13, '#d8432c')
    d.art('Chart', chart, 0)
    d.ink('Planul proiectului', GROT, 130, ink, 116, 96, 'left', maxw=1400)
    d.ink('Parcul de lângă gară  ·  aprilie – iunie 2027', GROT_TEXT, 46, '#6c7286', 120, 250, 'left')
    for k, t in enumerate(('aprilie', 'mai', 'iunie')):
        d.ink(t, GROT, 42, ink, x0 + (k * 4 + 2) * step, y0 - 124, v='middle')
    for i in range(12):
        d.ink('%d' % (i % 4 + 1), GROT_TEXT, 36, '#8a90a2', x0 + (i + .5) * step, y0 - 42, v='middle')
    for i, (t, s, n, _c, who) in enumerate(rows):
        y = y0 + (i + .5) * high
        d.ink(t, GROT, 46, ink, 124, y, 'left', 'middle', maxw=540)
        d.ink(who, GROT, 36, '#ffffff', x0 + (s + n / 2) * step, y, v='middle', maxw=n * step - 30)
    d.ink('Linia roșie: azi. Tot ce e în stânga ei ar trebui să fie gata.', GROT_TEXT, 40, '#6c7286', 124, 1530, 'left', 'middle')
    d.save('document', 'project-plan', 200)


# ---- calendars and planners ----

@design
def calendar_2028():
    d = Board(POSTER, '#f6efe2')
    ink, red, soft, green = '#2d2a26', '#cf4430', '#9a8f7e', '#3f6b57'

    def top(a):
        box(a, 0, 0, VW, 620, green)
        disc(a, 1330, 330, 180, '#f2b84b')
        for y, hh, c in ((430, 90, '#5b8a70'), (520, 70, '#8db08e'), (590, 46, '#f6efe2')):
            hills(a, y, hh, c, 4, 700)
        box(a, 0, 640, VW, 100, '#f6efe2')
    d.art('Hills', top, 0)
    d.ink('2028', GLOOCK, 400, '#f6efe2', 100, 110, 'left', tall=250)
    for m in range(12):
        x, y = 104 + m % 3 * 534, 740 + m // 3 * 410
        d.ink(LUNI[m], GLOOCK, 62, green, x + 8, y, 'left')
        month_of(d, 2028, m + 1, x, y + 108, 478, 43, 29, ink, soft, red)
    d.ink('An bisect: ai o zi în plus. Nu o da la ședințe.', GARAMOND_IT, 56, ink, VX, 2420, v='middle')
    d.save('poster', 'calendar-2028', 150)


@design
def cleaning_plan():
    d = Board(PAGE_A4, '#eaf6f4')
    teal, ink, coral, line = '#1f8a86', '#27403f', '#f2765a', '#cfe3e0'
    days_ = (('Luni', 'bucătăria', 'aragaz, chiuvetă, frigider'), ('Marți', 'baia', 'oglindă, duș, prosoape'), ('Miercuri', 'praful', 'rafturi, lămpi, ecrane'), ('Joi', 'podelele', 'aspirat, apoi mop'), ('Vineri', 'rufele', 'spălat, întins, strâns'), ('Sâmbătă', 'un sertar', 'doar unul, dar până la capăt'), ('Duminică', 'nimic', 'e odihnă, nu lene'))

    def page(a):
        box(a, 0, 0, PW, 560, teal)
        for i in range(12):
            disc(a, a.r.uniform(60, 1600), a.r.uniform(40, 480), a.r.uniform(14, 46), '#ffffff', opacity=.14)
        for i in range(7):
            y = 640 + i * 190
            box(a, 110, y, PW - 220, 166, '#ffffff', 30)
            box(a, 110, y, 300, 166, coral if i == 6 else teal, 30)
            box(a, 380, y, 30, 166, coral if i == 6 else teal)
            for k in range(3 if i < 6 else 0):
                tick(a, 1280 + k * 84, y + 54, 58, teal)
        box(a, 110, 1990, PW - 220, 250, 'none', 30, teal, 4)
        for i in range(2):
            box(a, 160, 2140 + i * 66, PW - 320, 2, line)
    d.art('Page', page, 0)
    paint(d, 'cleaning-bucket', 1370, 600, 440, 'foot')
    d.ink('Casă curată', SURF, 190, '#ffffff', 116, 110, 'left', maxw=1000)
    d.ink('câte 20 de minute pe zi, pe rând, fără martiri', GROT_TEXT, 46, '#d3efeb', 124, 390, 'left', maxw=980)
    for i, (day, what, how) in enumerate(days_):
        y = 640 + i * 190
        d.ink(day, GROT, 54, '#ffffff', 260, y + 83, v='middle', maxw=270)
        d.ink(what, GROT, 58, ink, 460, y + 60, 'left', 'middle')
        d.ink(how, GROT_TEXT, 38, '#6a8482', 460, y + 120, 'left', 'middle', maxw=780)
    d.ink('De cumpărat', GROT, 46, teal, 160, 2050, 'left', 'middle')
    d.save('document', 'cleaning-plan', 200)


@design
def trip_plan():
    d = Board(PAGE_A4, '#fdf6e8')
    navy, orange, ink, line = '#1f3b63', '#ee7d3b', '#2b2f3a', '#dccfb4'

    def page(a):
        box(a, 0, 0, PW, 600, '#bfe0ea')
        disc(a, 300, 210, 90, '#ffd573')
        cloud(a, 820, 130, 90, '#ffffff')
        hills(a, 500, 60, '#7fb6a4', 4, 700)
        box(a, 0, 610, PW, 120, '#fdf6e8')
        box(a, 0, 590, PW, 30, orange)
        for i in range(5):
            y = 800 + i * 190
            box(a, 110, y, 900, 166, '#ffffff', 26, line, 3)
            disc(a, 110 + 92, y + 83, 56, (navy, orange)[i % 2])
            for k in (1, 2):
                box(a, 300, y + 52 * k + 16, 670, 2, line)
        box(a, 1050, 800, 494, 926, navy, 30)
        for i in range(10):
            tick(a, 1094, 918 + i * 78, 42, '#ffffff', navy)
        box(a, 110, 1790, 1434, 430, '#fbe3c6', 30)
        for i in range(4):
            box(a, 160, 1938 + i * 74, 620, 2, '#d9b98c')
            box(a, 860, 1938 + i * 74, 634, 2, '#d9b98c')
    d.art('Page', page, 0)
    paint(d, 'suitcase', 1300, 620, 480, 'foot')
    d.ink('Plecăm!', SURF, 230, navy, 430, 190, 'left', maxw=620)
    field(d, 'Unde', 110, 730, 620, ink, line)
    field(d, 'De la', 780, 730, 340, ink, line)
    field(d, 'până la', 1160, 730, 384, ink, line)
    for i in range(5):
        y = 800 + i * 190
        d.ink('%d' % (i + 1), GROT, 64, '#ffffff', 202, y + 83, v='middle')
        d.ink('Ziua', GROT_TEXT, 32, '#8b8371', 300, y + 34, 'left', 'middle')
    d.ink('În bagaj', GROT, 54, '#ffffff', 1094, 866, 'left', 'middle')
    for i, t in enumerate(('acte și bilete', 'încărcătoare', 'medicamente', 'pantofi comozi', 'periuța de dinți', 'umbrela', 'o carte', 'gustări', 'cheile de acasă', 'chef')):
        d.ink(t, GROT_TEXT, 42, '#ffffff', 1160, 939 + i * 78, 'left', 'middle', maxw=350)
    d.ink('De rezervat', GROT, 48, navy, 160, 1852, 'left', 'middle')
    d.ink('Bani: cât am zis, cât a fost', GROT, 48, navy, 860, 1852, 'left', 'middle', maxw=634)
    d.save('document', 'trip-plan', 200)


@design
def garden_calendar():
    d = Board(POSTER, '#eef3df')
    green, ink, brown, line = '#3f7040', '#2c3626', '#8a5a38', '#c6d2ae'
    sow, plant, pick = '#e5b23c', '#6aa84f', '#d2543c'
    rows = (('Ridichi', (3, 4), (), (5, 6)), ('Spanac', (3, 4), (), (5, 6)), ('Mazăre', (3, 4), (), (6, 7)), ('Morcovi', (3, 5), (), (7, 10)), ('Roșii', (2, 3), (5, 5), (7, 9)), ('Ardei', (2, 3), (5, 5), (7, 9)), ('Castraveți', (5, 5), (), (7, 9)), ('Fasole', (5, 5), (), (7, 9)), ('Dovlecei', (5, 5), (), (6, 9)), ('Usturoi', (), (10, 11), (7, 7)))
    x0, y0, step, high = 490, 900, 96, 112

    def page(a):
        box(a, 0, 0, VW, 640, '#cfe2c0')
        hills(a, 560, 50, '#a8c98f', 4, 700)
        box(a, 0, 636, VW, 60, brown)
        for i in range(13):
            box(a, x0 + i * step - 1, y0 - 90, 2, 90 + len(rows) * high, line)
        for i, (_, s, p, k) in enumerate(rows):
            y = y0 + i * high
            box(a, 110, y, VW - 220, 2, line)
            for span_, c in ((s, sow), (p, plant), (k, pick)):
                if span_:
                    box(a, x0 + (span_[0] - 1) * step + 5, y + 26, (span_[1] - span_[0] + 1) * step - 10, high - 52, c, 30)
        box(a, 110, y0 + len(rows) * high, VW - 220, 2, line)
        for k, c in enumerate((sow, plant, pick)):
            box(a, 110 + k * 470, 2110, 90, 52, c, 26)
    d.art('Page', page, 0)
    paint(d, 'watering-can', 1380, 660, 560, 'foot')
    d.ink('Grădina', SURF, 260, green, 110, 90, 'left')
    d.ink('lună de lună', SURF, 120, brown, 420, 420, 'left')
    for i, t in enumerate(('I', 'F', 'M', 'A', 'M', 'I', 'I', 'A', 'S', 'O', 'N', 'D')):
        d.ink(t, GROT, 46, green, x0 + (i + .5) * step, y0 - 44, v='middle')
    for i, r in enumerate(rows):
        d.ink(r[0], GROT, 50, ink, 116, y0 + (i + .5) * high, 'left', 'middle')
    for k, t in enumerate(('semănat', 'plantat afară', 'cules')):
        d.ink(t, GROT, 46, ink, 220 + k * 470, 2136, 'left', 'middle')
    d.ink('Lunile sunt orientative: la munte așteptăm încă două, trei săptămâni. Roșiile și ardeii se seamănă în casă.', GROT_TEXT, 38, '#5f6b52', 110, 2230, 'left', maxw=1534)
    d.ink('Udăm seara. Lăudăm roșiile oricând.', GARAMOND_IT, 70, brown, VX, 2366, v='middle')
    d.save('poster', 'garden-calendar', 150)


@design
def family_week():
    d = Board(WIDE_A4, '#fff7ea')
    ink, line = '#3a3440', '#e6d8c2'
    who = (('Mama', '#ef7f6a'), ('Tata', '#5b93c9'), ('Maia', '#8f76c9'), ('Tudor', '#5fae7f'))
    names = ('Luni', 'Marți', 'Miercuri', 'Joi', 'Vineri', 'Sâmbătă', 'Duminică')
    x0, y0, w, high = 330, 430, 271, 258

    def page(a):
        for i in range(9):
            disc(a, 2339 - i * 90, 40, 70, ('#ffd9a8', '#ffc9b8', '#d9e8c8')[i % 3])
        box(a, 110, y0 - 110, AW - 220, 110 + 4 * high, '#ffffff', 34, line, 4)
        box(a, x0 + 5 * w, y0 - 108, 2 * w + 2, 106 + 4 * high, '#fff0d6', 30)
        for i in range(7):
            box(a, x0 + i * w, y0 - 108, 3, 106 + 4 * high, line)
        for i, (_, c) in enumerate(who):
            box(a, 112, y0 + i * high, AW - 224, 3, line)
            box(a, 136, y0 + i * high + 64, 170, 130, c, 36)
    d.art('Page', page, 0)
    d.ink('Săptămâna familiei', SURF, 170, '#d9634e', 116, 66, 'left', maxw=1400)
    d.ink('cine, unde, cu ce mașină', GARAMOND_IT, 60, ink, 1500, 240, 'left', 'foot')
    for i, n in enumerate(names):
        d.ink(n, GROT, 44, '#d9634e' if i > 4 else ink, x0 + (i + .5) * w, y0 - 54, v='middle')
    for i, (n, c) in enumerate(who):
        d.ink(n, GROT, 50, '#ffffff', 221, y0 + i * high + 129, v='middle', maxw=150)
    for i, j, t in ((0, 1, 'ședință\n17:00'), (2, 0, 'pian\n16:30'), (3, 2, 'fotbal\n17:00'), (1, 4, 'cumpără\nlapte'), (2, 3, 'teză la\nromână')):
        d.ink(t, HAND, 68, dark(who[i][1], .15), x0 + (j + .5) * w, y0 + (i + .5) * high, v='middle', maxw=w - 30)
    d.ink('Duminică la prânz completăm săptămâna următoare.', GROT_TEXT, 38, '#8a7f74', 116, 1570, 'left', 'middle')
    d.save('document', 'family-week', 200)


@design
def savings_tracker():
    d = Board(PAGE_A4, '#fdf1f2')
    rose, ink, gold, line = '#c9506b', '#40282f', '#e0a93b', '#eccdd3'

    def page(a):
        for i in range(10):
            for j in range(10):
                x, y = 212 + i * 137, 1010 + j * 112
                disc(a, x, y, 46, '#ffffff', gold if (i + j * 10) < 7 else line, 6)
                if i + j * 10 < 7:
                    disc(a, x, y, 38, gold)
    d.art('Coins', page, 0)
    paint(d, 'piggy-bank', 1230, 700, 620, 'foot')
    d.ink('O sută de', SURF, 130, rose, 116, 110, 'left')
    d.ink('bănuți', SURF, 260, rose, 110, 260, 'left', maxw=820)
    d.ink('Fiecare cerc colorat înseamnă 50 de lei.\nLa final ai 5 000 și nicio scuză.', GROT_TEXT, 44, ink, 120, 590, 'left', spacing=.16, maxw=800)
    field(d, 'Strâng pentru', 120, 880, 920, ink, rose)
    field(d, 'până la', 1090, 880, 440, ink, rose)
    for i in range(10):
        for j in range(10):
            n = i + j * 10 + 1
            d.ink(str(n), GROT, 34, '#ffffff' if n < 8 else '#c08a96', 212 + i * 137, 1010 + j * 112, v='middle')
    d.ink('Dacă ai scos ceva din pușculiță, șterge un cerc. Nu spunem nimănui.', GARAMOND_IT, 52, rose, PX, 2200, v='middle', maxw=1440)
    d.save('document', 'savings-tracker', 200)


# ---- diplomas ----

@design
def first_bike_ride():
    d = Board(WIDE_A4, '#bfe6f0')
    ink, red, green, white = '#24415a', '#e4573d', '#5fa85f', '#ffffff'

    def land(a):
        box(a, 0, 0, AW, AH, gradient(a, ('#a9dcec', '#dff3ee')))
        disc(a, 2060, 240, 120, '#ffd76a')
        cloud(a, 380, 230, 130, white)
        cloud(a, 1930, 480, 90, white)
        hills(a, 1120, 80, '#a5d08e', 4, AH)
        hills(a, 1240, 60, green, 4, AH, 1)
        box(a, 0, 1470, AW, 190, '#6b7480')
        for i in range(13):
            box(a, 30 + i * 190, 1556, 110, 14, '#ffe28a')
        box(a, 640, 130, 1060, 930, white, 60, opacity=.9)
    d.art('Land', land, 0)
    paint(d, 'bicycle', 420, 1520, 700, 'foot')
    paint(d, 'brave-teddy', 2010, 1500, 430, 'foot')
    d.ink('DIPLOMĂ', GROT, 62, red, AX, 190, letters=.2)
    d.ink('Fără roți\najutătoare!', BALOO, 190, ink, AX, 280, spacing=-.34, maxw=940)
    d.ink('Matei Cristea', SURF, 120, red, AX, 730, maxw=900)
    d.ink('a mers singur până la colț\nși înapoi, cu o singură julitură', GROT_TEXT, 48, ink, AX, 890, spacing=.06)
    signed(d, 1330, (('Bunicul', 'A ȚINUT DE ȘA'), ('2 mai 2027', 'DATA')), white, white, hand=HAND, xs=(AX - 190, AX + 330), wide=380, size=90, label_ink=white)
    d.save(DIPLOMA, 'first-bike-ride', 200)


@design
def fisherman_of_the_year():
    d = Board(WIDE_A4, '#f3ead3')
    teal, ink, rust, paper_ = '#1f5f69', '#24383b', '#bd5a31', '#f8f0dc'

    def lake(a):
        box(a, 0, 0, AW, AH, teal)
        box(a, 60, 60, AW - 120, AH - 120, paper_)
        frame_of(a, 84, 84, AW - 168, AH - 168, teal, 5)

        def water_():
            for i in range(6):
                y = 1270 + i * 56
                p = 'M60 %d' % y + ''.join('q40 -34 80 0t80 0' for _ in range(15)) + 'V1700H60Z'
                a.path(p, ('#9cc9c9', '#7fb6b9', '#62a2a8', '#4a8d95', '#367680', '#286570')[i])
        clipped(a, box_path(90, 90, AW - 180, AH - 180), water_)
    d.art('Lake', lake, 0)
    paint(d, 'fishing-rod', 1900, 1390, 640, 'foot')
    paint(d, 'orange-fish', 430, 1330, 420, 'foot', turn=-14)
    d.ink('TITLUL DE', SANS, 52, rust, AX - 90, 190, letters=.26)
    d.ink('Pescarul anului', GLOOCK, 210, teal, AX - 90, 270, maxw=1560)
    d.ink('i se acordă domnului', GARAMOND_IT, 58, ink, AX - 90, 560)
    d.ink('Costel Vădeanu', VIBES, 190, rust, AX - 90, 640, maxw=1300)
    d.ink('pentru un crap de 11 kilograme, crescut la 14\nîn timpul povestirii.', GARAMOND, 62, ink, AX - 90, 900, spacing=.02)
    signed(d, 1190, (('Nea Fane', 'MARTOR'), ('22 august 2027', 'BALTA SATULUI')), ink, rust, hand=HAND, xs=(AX - 330, AX + 220), wide=420, size=90)
    d.save(DIPLOMA, 'fisherman-of-the-year', 200)


@design
def karate_belt():
    d = Board(WIDE_A4, '#faf7f0')
    ink, red = '#1b1a1c', '#cf2e24'

    def sun(a):
        disc(a, 1760, 620, 430, red)
        for i in range(60):
            t = a.r.uniform(0, 360)
            stroke(a, [polar(1760, 620, t, 424), polar(1760, 620, t + 5, 436)], '#faf7f0', a.r.uniform(2, 6), .8)
        box(a, 0, 0, 70, AH, ink)
        box(a, 84, 0, 10, AH, red)
    d.art('Red sun', sun, 0)
    paint(d, 'black-belt', 1760, 650, 900)
    d.ink('Centura', EDIT, 190, ink, 200, 150, 'left')
    d.ink('neagră', EDIT_IT, 290, ink, 190, 320, 'left')
    d.ink('1 DAN  ·  KARATE', GROT, 52, red, 204, 690, 'left', letters=.1)
    d.ink('Adina Bratu', EDIT, 150, ink, 196, 820, 'left', maxw=1060)
    d.ink('a trecut examenul după șapte ani de antrenament,\n1 200 de ore și un singur „nu mai pot”.', GARAMOND, 60, ink, 204, 1030, 'left', spacing=.04)
    signed(d, 1420, (('Sensei Horia Manea', 'ANTRENOR'), ('19 iunie 2027', 'DATA'), ('Clubul Cocorul', 'PITEȘTI')), ink, red, hand=HAND, xs=(440, 1060, 1760), wide=480, size=86)
    d.save(DIPLOMA, 'karate-belt', 200)


@design
def robotics_contest():
    d = Board(WIDE_A4, '#101b3d')
    cyan, yellow, white = '#55d6f0', '#ffd24a', '#ffffff'

    def circuit(a):
        for x, y, p in ((0, 260, 'h180l70 70h170'), (0, 420, 'h110l60 60h250'), (0, 1330, 'h200l80 -80h120'), (0, 1480, 'h340l60 -60h260'), (AW, 1380, 'h-240l-70 70h-210'), (AW, 210, 'h-180l-60 -60h-230'), (AW, 1530, 'h-420l-40 -40h-180')):
            a.path('M%d %d%s' % (x, y, p), 'none', '#2c4a86', 9)
            n = [float(v) for v in re.findall(r'-?\d+', p)]
            disc(a, x + n[0] + n[1] + n[3], y + n[2], 16, '#101b3d', cyan, 8)
        glow(a, 560, 820, 620, '#2f6fd0', .6)
        a.path(burst_path(560, 820, 24, 470, 510), '#1b2f66')
        disc(a, 560, 820, 430, 'none', cyan, 6)
    d.art('Circuit', circuit, 0)
    paint(d, 'little-robot', 560, 1230, 640, 'foot')
    d.ink('LOCUL I', GROT, 120, yellow, 1180, 230, 'left')
    d.ink('Concursul de robotică', GROT, 110, white, 1180, 390, 'left', maxw=1040)
    d.ink('Echipa Șurubelnița', GLOOCK, 130, cyan, 1180, 600, 'left', maxw=1040)
    d.ink('Ilie, Sara, Bogdan și Ema', GROT, 54, white, 1184, 790, 'left', maxw=1040)
    d.ink('Robotul lor a sortat 40 de piulițe în 58 de\nsecunde și a făcut cu mâna juriului.', GROT_TEXT, 46, '#c3d0ef', 1184, 900, 'left', spacing=.14, maxw=1040)
    signed(d, 1330, (('Prof. Lia Petrescu', 'ORGANIZATOR'), ('15 mai 2027', 'SUCEAVA')), white, cyan, hand=HAND, xs=(1400, 1970), wide=440, size=86)
    d.save(DIPLOMA, 'robotics-contest', 200)


# ---- universities ----

@design
def conservatory_degree():
    d = Board(WIDE_A4, '#fbf5ea')
    wine, gold, ink = '#5a1a2c', '#b5893a', '#33202a'

    def side(a):
        box(a, AW - 720, 0, 720, AH, wine)
        box(a, AW - 744, 0, 12, AH, foil(a, 90))
        for i in range(5):
            y = 360 + i * 44
            a.path('M%d %dC%d %d %d %d %d %d' % (AW - 720, y, AW - 480, y - 200, AW - 260, y + 240, AW, y - 60), 'none', '#8a4358', 4)
        frame_of(a, 60, 60, AW - 860, AH - 120, foil(a, 20), 5)
        frame_of(a, 78, 78, AW - 896, AH - 156, gold, 2)
    d.art('Wine side', side, 0)
    paint(d, 'violin', AW - 360, 880, 470)
    x = (60 + AW - 800) / 2
    d.ink('ACADEMIA DE MUZICĂ DIN VĂLENI', ROMAN, 50, wine, x, 170, letters=.14, maxw=1300)
    d.ink('Diplomă de absolvire', COPPER, 190, wine, x, 290, maxw=1320)
    d.art('Ornament', lambda a: ornament(a, x, 560, 620, gold), 0)
    d.ink('Se acordă', GARAMOND_IT, 54, ink, x, 620)
    d.ink('Teodora Maria Sârbu', EDIT, 130, ink, x, 710, maxw=1300)
    d.ink('pentru absolvirea specializării Vioară, promoția 2027,\ncu recitalul de diplomă notat cu 10.', GARAMOND, 56, ink, x, 910, spacing=.04)
    d.ink('„Muzica începe unde tace sala.”', GARAMOND_IT, 54, gold, x, 1100)
    signed(d, 1400, (('Emil Ghica', 'RECTOR'), ('Livia Roman', 'PROFESOR DE VIOARĂ'), ('28 iunie 2027', 'DATA')), ink, gold, hand=COPPER, xs=(330, x, 2 * x - 330), wide=400, size=84)
    d.save(DIPLOMA, 'conservatory-degree', 200)


@design
def postgraduate_course():
    d = Board(WIDE_A4, '#f4f6fb')
    blue, ink, orange = '#1f3fae', '#161d33', '#ff7a3d'

    def shapes(a):
        for i in range(6):
            for j in range(9):
                x, y = AW - 110 - i * 184, 92 + j * 184
                k = (i * 5 + j * 3) % 7
                if i > 2 and k > 2 or i > 3 and k > 0:
                    continue
                c = (blue, '#9db4f5', orange, '#d8e1fb', blue, '#9db4f5', '#d8e1fb')[k]
                if k % 3 == 0:
                    a.path('M%d %dh184a184 184 0 0 1 -184 184Z' % (x - 92, y - 92), c)
                elif k % 3 == 1:
                    disc(a, x, y, 92, c)
                else:
                    a.path('M%d %dv-184a184 184 0 0 1 184 184Z' % (x - 92, y + 92), c)
    d.art('Shapes', shapes, 0)
    d.ink('Certificat', GROT, 220, ink, 150, 150, 'left')
    d.ink('de studii postuniversitare', GROT, 84, blue, 158, 420, 'left', maxw=1300)
    d.ink('Georgiana Toma', GLOOCK, 150, ink, 152, 640, 'left', maxw=1380)
    d.ink('a absolvit programul „Managementul proiectelor culturale”,\ndouă semestre, 60 de credite, media 9,70.', GROT_TEXT, 48, ink, 158, 870, 'left', spacing=.2, maxw=1200)
    d.ink('Universitatea din Văleni, Departamentul de Formare Continuă', GROT, 40, blue, 158, 1080, 'left', maxw=1200)
    signed(d, 1400, (('Doina Vasiliu', 'DIRECTOR DE PROGRAM'), ('9 iulie 2027', 'DATA')), ink, orange, hand=HAND, xs=(400, 1050), wide=480, size=92)
    d.save(DIPLOMA, 'postgraduate-course', 200)


@design
def agronomy_degree():
    d = Board(WIDE_A4, '#fbf6e4')
    green, gold, ink = '#35592f', '#c4922f', '#2d3424'

    def border(a):
        box(a, 0, 0, AW, AH, green)
        box(a, 70, 70, AW - 140, AH - 140, '#fbf6e4')
        for m, w in ((70, 10), (92, 3)):
            frame_of(a, m, m, AW - 2 * m, AH - 2 * m, foil(a, 30), w)
        for i in range(7):
            a.path('M95 %dQ%d %d %d %d' % (1480 + i * 14, AX, 1360 + i * 30, AW - 95, 1480 + i * 14), 'none', '#dfe3bd', 8)
    d.art('Green border', border, 0)
    paint(d, 'wheat-sheaf', 330, 1230, 480, 'foot')
    paint(d, 'wheat-sheaf', AW - 330, 1230, 480, 'foot', flip=True)
    d.ink('UNIVERSITATEA AGRARĂ DIN VĂLENI', ROMAN, 52, green, AX, 190, letters=.16, maxw=1700)
    d.ink('Facultatea de Agronomie', GARAMOND_IT, 54, ink, AX, 276)
    d.ink('Diplomă de inginer', BLACKLETTER, 190, green, AX, 370, maxw=1500)
    d.ink('se conferă domnului', GARAMOND_IT, 54, ink, AX, 610)
    d.ink('Vasile Andrei Pop', COPPER, 180, gold, AX, 690, maxw=1120)
    d.ink('titlul de inginer agronom, promoția 2027,\npentru lucrarea „Grâul de toamnă și seceta”.', GARAMOND, 56, ink, AX, 930, spacing=.02)
    signed(d, 1350, (('Nicolae Brad', 'RECTOR'), ('Otilia Suciu', 'DECAN'), ('1 iulie 2027', 'DATA')), ink, gold, hand=COPPER, xs=(560, AX, AW - 560), wide=420, size=86)
    d.save(DIPLOMA, 'agronomy-degree', 200)


@design
def pedagogy_graduate():
    d = Board(WIDE_A4, '#fdf7ef')
    teal, coral, ink, gold = '#2c7a7b', '#e0705a', '#2d3a3c', '#d9a441'

    def page(a):
        for r, c in ((560, '#dcefeb'), (430, '#bfe0da'), (300, '#f6cdbf'), (170, coral)):
            disc(a, 0, 0, r, c)
            disc(a, AW, 0, r, c)
        box(a, 0, AH - 40, AW, 40, teal)
    d.art('Corners', page, 0)
    paint(d, 'owl-on-books', 350, 1560, 560, 'foot')
    paint(d, 'graduation-cap', AW - 330, 1530, 480, 'foot')
    d.ink('UNIVERSITATEA DIN VĂLENI  ·  ȘTIINȚE ALE EDUCAȚIEI', SANS, 42, teal, AX, 150, letters=.12, maxw=1180)
    d.ink('De azi, profesoară!', SURF, 200, coral, AX, 270, maxw=1380)
    d.ink('Denisa Lungu', GLOOCK, 160, ink, AX, 590, maxw=1300)
    d.ink('a absolvit Pedagogia învățământului primar și preșcolar,\npromoția 2027, cu media 9,82 și cu buzunarele\npline de cretă colorată.', GROT_TEXT, 48, ink, AX, 810, spacing=.16, maxw=1360)
    signed(d, 1340, (('Magda Ciobanu', 'DECAN'), ('3 iulie 2027', 'DATA')), ink, gold, hand=HAND, xs=(AX - 280, AX + 280), wide=420, size=92)
    d.save(DIPLOMA, 'pedagogy-graduate', 200)
