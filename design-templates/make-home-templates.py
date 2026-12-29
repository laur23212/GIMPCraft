# Draws the templates for home and small business: cards, photo collages, a
# notice, a price list and a business card.
# Run it like make-templates.py, with MAKE_TEMPLATES set to the path of this file
# and STICKERS to an empty folder that these files were written to:
#
#   python3 tools/generate-craft-stickers.py $STICKERS

import math
import os

_here = os.path.dirname(os.path.abspath(os.environ['MAKE_TEMPLATES']))
with open(os.path.join(_here, 'make-templates.py')) as _f:
    exec(_f.read().split('# ---- Instagram posts ----')[0])

SCRIPT, SERIF, NOTO = 'Kaushan Script Regular', 'EB Garamond Medium', 'Noto Serif Display SemiBold'
BRUSH, ROUND, FAT = 'Caveat Brush Regular', 'Coiny Regular', 'Shrikhand Regular'

# as in gimptitlestyle.h
STYLES = {name: i for i, name in enumerate(
    l.split()[0].rstrip(',').replace('GIMP_TITLE_STYLE_', '')
    for l in open(os.path.join(_here, '..', 'app', 'operations', 'gimptitlestyle.h'))
    if l.strip().startswith('GIMP_TITLE_STYLE_'))}

# 300 dpi
A5, A6_WIDE, A4 = (1748, 2480), (1748, 1240), (2480, 3508)
CARD = (1004, 650)    # 85 x 55 mm
SQUARE_PHOTO, TALL_PHOTO = (2400, 2400), (2400, 3000)


class Page(Design):
    # maxw: the text gets smaller until it fits
    def words(self, text, font_name, size, value, x, y, align='center', maxw=None,
              spacing=0.0, letters=0.0, style=None):
        while True:
            layer = self.text(text, font_name, size, value, x, y, align,
                              spacing * size, letters * size)
            if not maxw or layer.get_width() <= maxw:
                break
            self.image.remove_layer(layer)
            size *= 0.97
        if style:
            effect = Gimp.DrawableFilter.new(layer, 'gimp:title-style', style[1])
            config = effect.get_config()
            config.set_property('style', STYLES[style[0]])
            config.set_property('size', float(size))
            effect.update()
            layer.append_filter(effect)
        return layer

    # cx, cy is the middle of the sticker
    def sticker(self, name, cx, cy, size, turn=0):
        path = os.path.join(os.environ['STICKERS'], name.replace(' ', '_') + '.svg')
        procedure = Gimp.get_pdb().lookup_procedure('file-svg-load')
        config = procedure.create_config()
        config.set_property('run-mode', Gimp.RunMode.NONINTERACTIVE)
        config.set_property('file', Gio.File.new_for_path(path))
        config.set_property('width', int(size))
        config.set_property('height', int(size))
        result = procedure.run(config)
        loaded = next(v for v in (result.index(i) for i in range(result.length()))
                      if isinstance(v, Gimp.Image))
        layer = Gimp.Layer.new_from_drawable(loaded.get_layers()[0], self.image)
        loaded.delete()
        self.image.insert_layer(layer, None, 0)
        layer.set_name(name.split('-', 1)[1])
        layer.set_offsets(int(cx - size / 2), int(cy - size / 2))
        if turn:
            layer = layer.transform_rotate(math.radians(turn), True, 0, 0)
        # without the empty border, for the handles
        Gimp.Selection.none(self.image)
        self.image.select_item(Gimp.ChannelOps.REPLACE, layer)
        _, some, x1, y1, x2, y2 = Gimp.Selection.bounds(self.image)
        Gimp.Selection.none(self.image)
        _, x, y = layer.get_offsets()
        layer.resize(x2 - x1, y2 - y1, x - x1, y - y1)
        return layer

    def line_frame(self, inset, width, value, page, radius=0):
        self.rect(inset, inset, self.w - 2 * inset, self.h - 2 * inset, value, 'Frame', radius)
        inset += width
        self.rect(inset, inset, self.w - 2 * inset, self.h - 2 * inset, page, 'Page',
                  max(0, radius - width))

    def confetti(self, colors, places):
        for i, (x, y, r) in enumerate(places):
            self.circle(x, y, r, colors[i % len(colors)], 'Confetti')


def only(name):
    return name in os.environ.get('ONLY', name).split(',')


# ---- Cards ----

def birthday():
    d = Page(A5, '#fff1d6')
    d.circle(874, 760, 640, '#ffd9a0', 'Sun')
    d.confetti(('#ef6461', '#3aa6a0', '#f4b740', '#6c63b5'), (
        (180, 200, 26), (420, 110, 18), (1330, 130, 24), (1580, 330, 18), (120, 640, 18),
        (1640, 760, 26), (150, 1130, 24), (1600, 1180, 18), (330, 420, 14), (1420, 500, 14)))
    d.sticker('paper-Balloons', 400, 700, 560, -8)
    d.sticker('paper-Balloons', 1350, 700, 560, 8)
    d.sticker('paper-Birthday cake', 874, 730, 840)
    d.words('You are invited to', BRUSH, 120, '#3b2a4a', 874, 1175)
    d.words("Maria's birthday", FAT, 250, '#ef6461', 874, 1310, maxw=1500, style=('STICKER', 'Sticker'))
    d.rect(230, 1690, 1288, 420, '#3aa6a0', 'Card', 60)
    d.words('Saturday, 14 June, 4 pm', BOLD, 84, '#ffffff', 874, 1748, maxw=1160)
    d.words('12 Main Street, Your City', MEDIUM, 66, '#ffffff', 874, 1880, maxw=1160)
    d.words('Cake, games and music', BRUSH, 80, '#fff1d6', 874, 1982, maxw=1160)
    d.words('Please tell us by 7 June: 0700 000 000', MEDIUM, 52, '#3b2a4a', 874, 2230, maxw=1500)
    d.save('card', 'birthday-invitation', 300)


def wedding():
    d = Page(A5, '#f7f1e6')
    d.line_frame(80, 6, '#b98a3a', '#fbf8f1')
    d.line_frame(108, 2, '#b98a3a', '#fbf8f1')
    d.photo(474, 250, 800, 800, '#e6ddca', '#b98a3a', ellipse=True)
    for x, turn in ((470, -38), (1278, 38)):
        d.sticker('paper-Leafy branch', x, 950, 330, turn)
        d.sticker('paper-Layered flower', x + (60 if x < 874 else -60), 1010, 210)
    d.words('TOGETHER WITH THEIR FAMILIES', MEDIUM, 46, '#5c4a30', 874, 1150, letters=0.16, maxw=1360)
    d.words('Ana & Mihai', NOTO, 260, '#d9a441', 874, 1240, maxw=1380, style=('ROYAL', 'Royal gold'))
    d.words('invite you to their wedding', SERIF, 92, '#5c4a30', 874, 1610, maxw=1360)
    d.rect(774, 1760, 200, 4, '#b98a3a', 'Line')
    d.words('Saturday, 6 September, at 3 pm', SERIF, 88, '#3d3122', 874, 1810, maxw=1360)
    d.words("St. Mary's Church, Your City", SERIF, 72, '#3d3122', 874, 1935, maxw=1360)
    d.words('and after that at the Garden Restaurant', SERIF, 72, '#3d3122', 874, 2030, maxw=1360)
    d.words('Please answer by 1 August: 0700 000 000', SERIF, 58, '#8a6a34', 874, 2210, maxw=1360)
    d.save('card', 'wedding-invitation', 300)


def save_the_date():
    d = Page(A5, '#fbf4ef')
    d.photo(0, 0, 1748, 1500, '#f0dcd6', '#c98a92')
    d.rect(120, 1330, 1508, 1030, '#fffdfa', 'Card', 24)
    d.sticker('wedding-Flower corner', 330, 1500, 560)
    d.words('SAVE THE DATE', NOTO, 150, '#8a4a57', 900, 1560, maxw=1250, letters=0.06)
    d.words('Ana & Paul', SCRIPT, 230, '#d17c8c', 874, 1770, maxw=1300)
    d.rect(774, 2072, 200, 4, '#d9a5ad', 'Line')
    d.words('Saturday, 12 June 2027', SERIF, 96, '#4a3b38', 874, 2110, maxw=1300)
    d.words('Invitation to follow', SERIF, 66, '#8a6f6a', 874, 2240, maxw=1300)
    d.save('card', 'save-the-date', 300)


def wedding_thanks():
    d = Page(A6_WIDE, '#f3ece2')
    d.photo(60, 60, 1010, 1120, '#e6ddca', '#b98a3a')
    d.sticker('wedding-Satin bow', 1070, 190, 330, 12)
    d.words('Thank\nyou', SCRIPT, 210, '#8a6a34', 1405, 260, maxw=560, spacing=-0.35)
    d.words('for celebrating\nour day with us', SERIF, 76, '#5c4a30', 1405, 790, maxw=570)
    d.words('Ana & Paul', SCRIPT, 92, '#c98a92', 1405, 995, maxw=560)
    d.words('12.06.2027', MEDIUM, 40, '#5c4a30', 1405, 1125, letters=0.16, maxw=560)
    d.save('card', 'wedding-thank-you', 300)


def wedding_menu():
    d = Page((1240, 2480), '#fbf8f1')
    d.line_frame(60, 4, '#9dbb8e', '#fffefb')
    d.sticker('wedding-Flower wreath', 620, 430, 640)
    d.words('A & P', SCRIPT, 110, '#6f9670', 620, 362, maxw=250)
    d.words('MENU', NOTO, 120, '#4f6b50', 620, 790, letters=0.2)
    for i, (course, dish) in enumerate((
            ('Starter', 'Cheese, olives and fresh bread'), ('Soup', 'Cream of roasted tomatoes'),
            ('Main course', 'Salmon with lemon and vegetables'), ('Dessert', 'Wedding cake with berries'))):
        y = 1030 + 310 * i
        d.words(course, SCRIPT, 92, '#d17c8c', 620, y, maxw=1000)
        d.words(dish, SERIF, 66, '#4a4a40', 620, y + 125, maxw=1000)
    d.words('Enjoy your meal!', SERIF, 60, '#6f9670', 620, 2290, maxw=1000)
    d.save('card', 'wedding-menu', 300)


def thanks():
    d = Page(A6_WIDE, '#dcebe3')
    d.photo(90, 90, 700, 1060, '#ffffff', '#7ba695')
    d.words('Thank\nyou!', FAT, 300, '#e4685d', 1270, 170, maxw=820, spacing=-0.22, style=('PAPER', 'Paper'))
    d.words('for the lovely time\nand the beautiful gift', BRUSH, 96, '#2f4a40', 1270, 745, maxw=800)
    d.words('With love, Elena', SCRIPT, 84, '#e4685d', 1270, 1010, maxw=800)
    d.sticker('paper-Tape', 440, 95, 330, -3)
    d.sticker('paper-Layered flower', 170, 1070, 290, -12)
    d.save('card', 'thank-you', 300)


def christmas():
    d = Page(A5, '#7d1b2a')
    snow = ((210, 260), (480, 150), (1240, 170), (1530, 330), (160, 700), (1600, 800),
            (330, 1000), (1450, 1080), (720, 240), (1010, 130), (120, 1350), (1640, 1400))
    for i, (x, y) in enumerate(snow):
        d.circle(x, y, 10 + 5 * (i % 3), '#f3dede', 'Snow')
    d.words('Merry Christmas', SCRIPT, 260, '#e0a83c', 874, 240, maxw=1480, style=('ROYAL', 'Royal gold'))
    d.photo(374, 700, 1000, 900, '#f7ead8', '#b04a55')
    d.circle(300, 2900, 1000, '#ffffff', 'Snow hill')
    d.circle(1500, 3050, 1050, '#ffffff', 'Snow hill')
    d.sticker('paper-Pine tree', 330, 1680, 620)
    d.sticker('paper-Snowman', 1420, 1720, 560)
    d.sticker('paper-Gift box', 640, 1880, 330, -5)
    d.words('and a Happy New Year!', BRUSH, 130, '#7d1b2a', 874, 2100, maxw=1300)
    d.words('The Popescu family', SERIF, 84, '#3a2a2c', 874, 2280, maxw=1300)
    d.save('card', 'christmas-card', 300)


# ---- Photos ----

def love_story():
    d = Page(TALL_PHOTO, '#fbf1ee')
    d.photo(120, 120, 2160, 1330, '#f3d9d6', '#b8606e')
    d.photo(120, 1530, 680, 860, '#f0e3d2', '#a5803f')
    d.photo(860, 1530, 680, 860, '#e3e9dc', '#6f8a5e')
    d.photo(1600, 1530, 680, 860, '#f3d9d6', '#b8606e')
    d.sticker('wedding-Flower corner', 290, 290, 640)
    d.sticker('wedding-Two hearts', 2130, 1440, 330, 8)
    d.words('Our love story', SCRIPT, 230, '#b8606e', 1200, 2470, maxw=1900)
    d.words('ANA & PAUL  .  SINCE 2021', MEDIUM, 62, '#8a5a60', 1200, 2800, letters=0.18, maxw=1900)
    d.save('collage', 'love-story', 300)


TINTS = (('#f3c9b5', '#a35a3c'), ('#bcd9d2', '#3f7a6e'), ('#f4e0a6', '#9a7424'),
         ('#c9cfe8', '#525c97'), ('#e6c5d6', '#94506f'), ('#cfdcb6', '#61783a'))


def collage(name, size, places, gap, title=None, corner=None):
    d = Page(size, '#ffffff')
    for i, (x, y, w, h) in enumerate(places):
        d.photo(x, y, w, h, *TINTS[i % len(TINTS)])
    if title:
        d.words(title, SCRIPT, 200, '#3a3a40', size[0] // 2, size[1] - 350, maxw=size[0] - 400)
    d.save('collage', name, 300)


def before_after():
    d = Page((2400, 2400), '#ffffff')
    d.photo(0, 0, 1188, 2400, '#cfd3da', '#6a7280')
    d.photo(1212, 0, 1188, 2400, '#f6d79a', '#a9731c')
    for x, text, value, ink in ((594, 'BEFORE', '#2b2f38', '#ffffff'), (1806, 'AFTER', '#ffc233', '#2b2f38')):
        d.rect(x - 330, 2090, 660, 190, value, 'Label', 95)
        d.words(text, BLACK, 110, ink, x, 2118)
    d.circle(1200, 1200, 130, '#ffffff', 'Circle')
    d.polygon([1160, 1130, 1260, 1200, 1160, 1270], '#2b2f38', 'Arrow')
    d.save('collage', 'before-and-after', 300)


def polaroids():
    d = Page((3000, 2400), '#d9c3a5')
    d.words('Our summer', SCRIPT, 290, '#5a3d28', 1500, 80, maxw=1800)
    for row, line in enumerate((560, 1450)):
        points, back = [], []
        for i in range(61):
            x = 50 * i
            y = line + 70 * math.sin(math.pi * x / 3000)
            points += [x, y]
            back = [x, y + 9] + back
        d.polygon(points + back, '#8a6243', 'String')
        for i, x in enumerate((190, 880, 1570, 2260)):
            y = int(line + 70 * math.sin(math.pi * (x + 275) / 3000)) - 12
            shadow = d.rect(x + 12, y + 16, 550, 690, '#3a2415', 'Shadow')
            shadow.set_opacity(28)
            d.rect(x, y, 550, 690, '#fffdf8', 'Paper')
            d.photo(x + 35, y + 60, 480, 480, *TINTS[(i + 3 * row) % 6])
            d.words(('beach', 'friends', 'sunset', 'road trip', 'ice cream', 'mountains', 'camping', 'home')[i + 4 * row],
                    BRUSH, 82, '#4a3a30', x + 275, y + 566)
            d.rect(x + 257, y - 42, 36, 110, '#c98d4e', 'Peg', 8)
            d.rect(x + 257, y + 4, 36, 10, '#7a5230', 'Peg', 3)
    d.save('collage', 'photo-wall', 300)


# ---- Selling ----

def for_sale():
    d = Page(A4, '#ffffff')
    d.rect(0, 0, 2480, 640, '#ffc928', 'Head')
    d.words('FOR SALE', BLACK, 420, '#1f2430', 1240, 60, maxw=2160)
    d.photo(160, 760, 1420, 1240, '#e3e8ee', '#7b8797')
    d.photo(1640, 760, 680, 595, '#e3e8ee', '#7b8797')
    d.photo(1640, 1405, 680, 595, '#e3e8ee', '#7b8797')
    d.words('Name of the item', BLACK, 170, '#1f2430', 160, 2080, 'left', maxw=2160)
    d.words('Like new, used for one year.\nWith the box and all the parts.\nYou can try it before you buy.', MEDIUM, 86,
            '#3c4454', 160, 2330, 'left', maxw=1250)
    d.rect(1520, 2340, 800, 400, '#e23d3d', 'Price', 50)
    d.words('250 lei', BLACK, 190, '#ffffff', 1920, 2420, maxw=700)
    d.rect(0, 2960, 2480, 548, '#1f2430', 'Panel')
    d.words('CALL', BOLD, 90, '#ffc928', 1240, 3010, letters=0.12)
    d.words('0700 000 000', BLACK, 250, '#ffffff', 1240, 3110, maxw=2160)
    d.save('business', 'for-sale', 300)


def price_list():
    d = Page(A4, '#1f3a34')
    d.line_frame(90, 8, '#d9b36a', '#1f3a34')
    d.sticker('paper-Coffee cup', 1240, 390, 420)
    d.words('Menu', FAT, 420, '#d9b36a', 1240, 560)
    y = 1120
    for head, items in (('Drinks', (('Coffee', '10 lei'), ('Tea', '9 lei'), ('Lemonade', '15 lei'), ('Hot chocolate', '16 lei'))),
                        ('Sweets', (('Apple pie', '18 lei'), ('Cheesecake', '22 lei'), ('Pancakes', '20 lei'), ('Ice cream', '14 lei')))):
        d.words(head, SCRIPT, 200, '#f6ead2', 300, y, 'left')
        y += 300
        # one text for every column: easy to change, and always in line
        names = d.words('\n'.join(i[0] for i in items), MEDIUM, 100, '#ffffff', 300, y, 'left', spacing=0.28)
        d.words('\n'.join(i[1] for i in items), BOLD, 100, '#d9b36a', 2180, y, 'right', spacing=0.28)
        y += names.get_height() + 110
    d.words('Open every day, 8 am to 9 pm', MEDIUM, 72, '#f6ead2', 1240, 3230, maxw=1900)
    d.save('business', 'price-list', 300)


def business_card():
    d = Page(CARD, '#ffffff')
    d.rect(0, 0, 330, 650, '#17324d', 'Side')
    d.rect(330, 0, 12, 650, '#f2a541', 'Line')
    d.photo(55, 215, 220, 220, '#ffffff', '#17324d', ellipse=True)
    d.words('Ana Popescu', BLACK, 74, '#17324d', 400, 110, 'left', maxw=550)
    d.words('Photographer', BOLD, 38, '#d08322', 402, 212, 'left', maxw=550)
    d.words('0700 000 000\nana@example.com\nwww.example.com\n12 Main Street, Your City', MEDIUM, 32, '#3c4454',
            402, 350, 'left', maxw=550, spacing=0.3)
    d.save('business', 'business-card', 300)


g = 60
for name, make in (
        ('birthday-invitation', birthday), ('wedding-invitation', wedding), ('save-the-date', save_the_date),
        ('wedding-thank-you', wedding_thanks), ('wedding-menu', wedding_menu), ('love-story', love_story),
        ('thank-you', thanks),
        ('christmas-card', christmas),
        ('two-photos', lambda: collage('two-photos', (2400, 2400), (
            (g, g, 1110, 1900), (1230, g, 1110, 1900)), g, 'A day to remember')),
        ('four-photos', lambda: collage('four-photos', (2400, 2400), (
            (g, g, 1290, 1110), (1410, g, 930, 1110), (g, 1230, 930, 1110), (1050, 1230, 1290, 1110)), g)),
        ('six-photos', lambda: collage('six-photos', (3000, 2400), (
            (g, g, 1410, 1500), (1530, g, 675, 720), (2265, g, 675, 720), (1530, 840, 1410, 720),
            (g, 1620, 1410, 720), (1530, 1620, 1410, 720)), g)),
        ('before-and-after', before_after), ('photo-wall', polaroids),
        ('for-sale', for_sale), ('price-list', price_list), ('business-card', business_card)):
    if only(name):
        make()
