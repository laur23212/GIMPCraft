# Draws the event templates: schedules, workshops, conferences and Wi-Fi signs.
# Run it like make-templates.py, with MAKE_TEMPLATES set to the path of this file.
#
# The photos are CC0, from Wikimedia Commons: see photos/README.md.

import math
import os

_here = os.path.dirname(os.path.abspath(os.environ['MAKE_TEMPLATES']))
with open(os.path.join(_here, 'make-templates.py')) as _f:
    exec(_f.read().split('# ---- Instagram posts ----')[0])

SCRIPT, TALL = 'Kaushan Script Regular', BEBAS
A4 = (1240, 1754)
K = A4[0] / 1000    # the layouts below are 1000 wide


def s(v):
    return int(round(v * K))


class Page(Design):
    def __init__(self, background):
        super().__init__(A4, background)

    def box(self, x0, y0, x1, y1, value, name='Shape', radius=0):
        return self.rect(s(x0), s(y0), s(x1 - x0), s(y1 - y0), value, name, s(radius))

    def poly(self, points, value, name='Shape'):
        return self.polygon([p * K for p in points], value, name)

    # maxw: the text gets smaller until it fits
    def words(self, text, font_name, size, value, x, y, align='left', maxw=None,
              spacing=0.0, letters=0.0):
        layer = self.text(text, font_name, s(size), value, s(x), s(y), align,
                          spacing * K, letters * K)
        while maxw and layer.get_width() > s(maxw):
            self.image.remove_layer(layer)
            size -= 2
            layer = self.text(text, font_name, s(size), value, s(x), s(y), align,
                              spacing * K, letters * K)
        return layer

    def frame(self, x0, y0, x1, y1, ellipse=False, picture=None, gray=False):
        x, y, w, h = s(x0), s(y0), s(x1 - x0), s(y1 - y0)
        group = self.photo(x, y, w, h, '#d4d4d8', '#77777d', ellipse)
        if picture:
            layer = Gimp.file_load_layer(
                Gimp.RunMode.NONINTERACTIVE, self.image,
                Gio.File.new_for_path(os.path.join(_here, 'photos', picture)))
            # in before the other goes out: an empty group loses its mask
            old = group.get_children()
            self.image.insert_layer(layer, group, 0)
            scale = max(w / layer.get_width(), h / layer.get_height())
            lw, lh = math.ceil(layer.get_width() * scale), math.ceil(layer.get_height() * scale)
            layer.scale(lw, lh, False)
            layer.set_offsets(x + (w - lw) // 2, y + (h - lh) // 2)
            if gray:
                layer.desaturate(Gimp.DesaturateMode.LUMINANCE)
            # what the frame hides would only make the file bigger
            layer.resize(w, h, layer.get_offsets()[1] - x, layer.get_offsets()[2] - y)
            for empty in old:
                self.image.remove_layer(empty)
            layer.set_name('Photo')
        return group


def schedule(name, background, accent, title, date, items, picture):
    d = Page(background)
    d.frame(540, 330, 1000, 1414, picture=picture, gray=True)
    shade = d.box(540, 330, 1000, 1414, '#000000', 'Shade')
    shade.set_opacity(62)
    d.poly([537, 327, 720, 327, 560, 1414, 537, 1414], background, 'Panel')
    d.words(title, TALL, 190, '#ffffff', 60, 60, maxw=880)
    d.words(date, TALL, 68, accent, 64, 240)
    d.words('SCHEDULE', TALL, 80, '#ffffff', 60, 355)
    d.box(60, 452, 400, 460, '#ffffff', 'Line')
    y = 490
    for n, (what, note) in enumerate(items):
        d.words('%d:00 - %d:00' % (10 + n, 11 + n), TALL, 56, accent, 60, y)
        d.words(what, BOLD, 27, '#ffffff', 60, y + 58, maxw=500)
        d.words(note, MEDIUM, 23, '#cfcfd4', 60, y + 96, maxw=500)
        y += 160
    for n, speaker in enumerate(('Speaker one', 'Speaker two', 'Speaker three')):
        top = 500 + n * 265
        d.frame(720, top, 890, top + 170, ellipse=True)
        d.words(speaker, BOLD, 26, '#ffffff', 805, top + 186, 'center')
    d.words('12 Main Street, Your City  ·  yourwebsite.com', MEDIUM, 24, '#ffffff', 60, 1345)
    d.save('poster', name, 150)


def workshop(name, background, line, accent, title, motto, about, hours, day):
    d = Page(background)
    d.words(title, TALL, 180, '#ffffff', 80, 90, maxw=840, spacing=-20)
    for i in range(2):
        for j in range(2):
            d.box(80 + i * 88, 500 + j * 88, 156 + i * 88, 576 + j * 88, line, radius=24)
    d.box(300, 500, 920, 506, line, 'Line')
    d.words(motto, MEDIUM, 36, '#ffffff', 300, 535, maxw=620)
    d.box(300, 656, 920, 662, line, 'Line')
    for cx in (660, 840):
        for k in range(4):
            c, n = round(math.cos(math.pi / 2 * k)), round(math.sin(math.pi / 2 * k))
            points = []
            for px, py in ((0, 0), (75, -75), (75, 0)):
                points += [cx + px * c - py * n, 780 + px * n + py * c]
            d.poly(points, accent, 'Ornament')
    d.words(hours, TALL, 140, '#ffffff', 920, 900, 'right', maxw=470, spacing=-20)
    d.words(day, TALL, 140, '#ffffff', 920, 1190, 'right', maxw=470)
    d.words(about, MEDIUM, 31, '#ffffff', 80, 940, maxw=370)
    d.words('Register now at:\nyourwebsite.com', BOLD, 34, '#ffffff', 80, 1240)
    d.save('poster', name, 150)


def conference(name, side, block, ink, title, sub, who, place, when, button, picture):
    d = Page(side)
    d.box(150, 0, 850, 430, block, 'Head')
    d.words(title, BLACK, 104, ink, 500, 75, 'center', maxw=860, spacing=-8)
    d.box(140, 335, 860, 343, ink, 'Line')
    d.words(sub, MEDIUM, 34, ink, 500, 362, 'center', maxw=760)
    d.frame(100, 440, 900, 960, picture=picture)
    d.box(0, 900, 560, 985, block, 'Name label')
    d.words(who, BOLD, 38, ink, 50, 918, maxw=480)
    d.box(100, 1030, 620, 1038, ink, 'Line')
    d.words(place, MEDIUM, 32, ink, 100, 1062, maxw=800)
    d.words(when, BLACK, 60, ink, 100, 1110, maxw=800)
    d.box(220, 1225, 780, 1315, block, 'Button')
    d.words(button, BLACK, 40, ink, 500, 1245, 'center', maxw=520)
    d.words('yourwebsite.com', MEDIUM, 30, ink, 500, 1345, 'center')
    d.save('poster', name, 150)


def wifi_sign(name, background, ink, heading, double):
    d = Page(background)
    d.box(35, 35, 965, 1379, ink, 'Frame')
    d.box(41, 41, 959, 1373, background, 'Page')
    if double:
        d.box(55, 55, 945, 1359, ink, 'Frame')
        d.box(57, 57, 943, 1357, background, 'Page')
    d.words('Welcome', SCRIPT, 190, ink, 500, 100, 'center', maxw=820)
    for r in (330, 220, 110):
        points = []
        outer, inner = r, r - 56
        for i in range(31):
            a = math.radians(225 + 3 * i)
            points += [500 + outer * math.cos(a), 720 + outer * math.sin(a)]
        for i in range(30, -1, -1):
            a = math.radians(225 + 3 * i)
            points += [500 + inner * math.cos(a), 720 + inner * math.sin(a)]
        d.poly(points, ink, 'Wi-Fi sign')
    points = [500, 720]
    for i in range(31):
        a = math.radians(225 + 3 * i)
        points += [500 + 46 * math.cos(a), 720 + 46 * math.sin(a)]
    d.poly(points, ink, 'Wi-Fi sign')
    d.words(heading, BLACK, 118, ink, 500, 760, 'center', maxw=800)
    for y, label in ((960, 'NETWORK'), (1140, 'PASSWORD')):
        d.words(label, BOLD, 38, ink, 500, y, 'center', letters=10)
        d.box(180, y + 58, 820, y + 138, ink, 'Box', 14)
        d.box(183, y + 61, 817, y + 135, background, 'Box inside', 11)
    d.save('sign', name, 150)


schedule('business-day', '#151518', '#f5a623', 'BUSINESS DAY', 'OCTOBER 23', (
    ('REGISTRATION + BREAKFAST', 'Meet the other guests'),
    ('OPENING SESSION', 'Welcome and plans'),
    ('GROWING WITH PURPOSE', 'Talk and questions'),
    ('BETTER PERFORMANCE', 'Workshop'),
    ('CLOSING', 'Thanks and next steps')), 'concert.jpg')
schedule('open-school', '#10243f', '#6fd3c7', 'OPEN SCHOOL', 'SATURDAY, MAY 17', (
    ('WELCOME', 'Main entrance'), ('CLASSROOM TOURS', 'With our teachers'),
    ('SCIENCE SHOW', 'In the lab'), ('SPORTS', 'On the field'),
    ('QUESTIONS', 'Meet the principal')), 'umbrellas.jpg')
schedule('wellness-day', '#1f2b23', '#c9e265', 'WELLNESS DAY', 'JUNE 8', (
    ('MORNING YOGA', 'Bring a mat'), ('HEALTHY BREAKFAST', 'In the garden'),
    ('BREATHING CLASS', 'For everyone'), ('NATURE WALK', 'Easy route'),
    ('CLOSING CIRCLE', 'Tea and talk')), 'umbrellas.jpg')

workshop('leadership-workshop', '#35215c', '#6c52a3', '#e4572e', 'TEAM LEADERSHIP\nWORKSHOP',
         'Empowering people.\nBuilding teams.',
         'Join us for a day of\nideas, practice and\nnew connections.', '10 AM\n- 4 PM', '25 SEP')
workshop('photography-workshop', '#123c3a', '#2f7a72', '#f2b134', 'PHOTOGRAPHY\nWORKSHOP',
         'See the light.\nTell the story.',
         'A hands-on day for\nbeginners. Bring any\ncamera or phone.', '9 AM\n- 3 PM', '12 APR')
workshop('cooking-workshop', '#7a1f2b', '#b4505c', '#ffc857', 'HOME COOKING\nWORKSHOP',
         'Fresh food.\nSimple methods.',
         'Cook three dishes\nwith our chef and\ntake them home.', '11 AM\n- 2 PM', '6 JUN')

conference('marketing-conference', '#d9d9d9', '#f6c884', '#1d1d1f', 'MARKETING\nCONFERENCE',
           'on business and research', 'WITH YOUR SPEAKER', '12 Main Street, Your City',
           'AUGUST 22 / 5 PM', 'TICKETS ON WEB', 'smallroom.jpg')
conference('online-conference', '#e8eefb', '#ffd23f', '#0b2a6b', 'ONLINE\nCONFERENCE',
           'one day, from anywhere', 'HOSTED BY YOUR NAME', 'Live on the web',
           'MARCH 4 / 10 AM', 'JOIN FOR FREE', 'brightroom.jpg')
conference('health-forum', '#e6efe9', '#9fd8c0', '#12372a', 'HEALTH\nFORUM',
           'care, prevention and science', 'WITH OUR DOCTORS', 'City Hall, Your City',
           'MAY 30 / 9 AM', 'RESERVE A SEAT', 'brightroom.jpg')

wifi_sign('wifi-classic', '#ffffff', '#111111', 'Wi-Fi', False)
wifi_sign('wifi-cafe', '#f3e9dc', '#4a2c1d', 'Wi-Fi', True)
wifi_sign('wifi-night', '#14233b', '#f5c56b', 'FREE WI-FI', True)
