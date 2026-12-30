# Draws the design templates of GIMPCraft and their previews. The results are
# committed, so this only has to run after a change:
#
#   gimp-console-3.3 -i --batch-interpreter python-fu-eval \
#     -b "import os; exec(open(os.environ['MAKE_TEMPLATES']).read())" --quit
#
# with MAKE_TEMPLATES set to the path of this file.

import lzma
import os
import gi
gi.require_version('Gimp', '3.0')
gi.require_version('Gegl', '0.4')
from gi.repository import Gimp, Gegl, Gio, GLib

OUT = os.path.dirname(os.path.abspath(os.environ['MAKE_TEMPLATES']))

BLACK, BOLD, MEDIUM, BEBAS = ('Montserrat Black', 'Montserrat Bold',
                              'Montserrat Medium', 'Bebas Neue Regular')
SQUARE, STORY, WIDE, A3 = (1080, 1080), (1080, 1920), (1280, 720), (1754, 2480)


def font(name):
    found = Gimp.Font.get_by_name(name)
    if found is None:
        names = [f.get_name() for f in Gimp.fonts_get_list(name)]
        raise ValueError('no font %s, but %s' % (name, names))
    return found


def color(value):
    return Gegl.Color.new(value)


# As NAME.xcf.xz, a tenth of the size
def save_small(image, path):
    Gimp.file_save(Gimp.RunMode.NONINTERACTIVE, image, Gio.File.new_for_path(path), None)
    with open(path, 'rb') as file, open(path + '.xz', 'wb') as small:
        small.write(lzma.compress(file.read(), preset=9 | lzma.PRESET_EXTREME))
    os.remove(path)


class Design:
    def __init__(self, size, background):
        self.w, self.h = size
        self.image = Gimp.Image.new(self.w, self.h, Gimp.ImageBaseType.RGB)
        self.image.undo_disable()
        self.rect(0, 0, self.w, self.h, background, 'Background')

    def _fill_selection(self, value, name):
        _, _, x1, y1, x2, y2 = Gimp.Selection.bounds(self.image)
        layer = Gimp.Layer.new(self.image, name, x2 - x1, y2 - y1,
                               Gimp.ImageType.RGBA_IMAGE, 100,
                               Gimp.LayerMode.NORMAL)
        layer.fill(Gimp.FillType.TRANSPARENT)
        self.image.insert_layer(layer, None, 0)
        layer.set_offsets(x1, y1)
        Gimp.context_set_foreground(color(value))
        layer.edit_fill(Gimp.FillType.FOREGROUND)
        Gimp.Selection.none(self.image)
        return layer

    def rect(self, x, y, w, h, value, name='Shape', radius=0):
        op = Gimp.ChannelOps.REPLACE
        if radius:
            self.image.select_round_rectangle(op, x, y, w, h, radius, radius)
        else:
            self.image.select_rectangle(op, x, y, w, h)
        return self._fill_selection(value, name)

    def circle(self, cx, cy, r, value, name='Circle'):
        self.image.select_ellipse(Gimp.ChannelOps.REPLACE,
                                  cx - r, cy - r, 2 * r, 2 * r)
        return self._fill_selection(value, name)

    def polygon(self, points, value, name='Shape'):
        self.image.select_polygon(Gimp.ChannelOps.REPLACE, points)
        return self._fill_selection(value, name)

    # x is the left edge, the center or the right edge, as align says
    def text(self, text, font_name, size, value, x, y, align='left', spacing=0.0,
             letters=0.0):
        layer = Gimp.TextLayer.new(self.image, text,
                                   font(font_name), size,
                                   Gimp.Unit.pixel())
        self.image.insert_layer(layer, None, 0)
        layer.set_color(color(value))
        layer.set_line_spacing(spacing)
        layer.set_letter_spacing(letters)
        layer.set_justification({'left':   Gimp.TextJustification.LEFT,
                                 'center': Gimp.TextJustification.CENTER,
                                 'right':  Gimp.TextJustification.RIGHT}[align])
        w = layer.get_width()
        layer.set_offsets(int(x - {'left': 0, 'center': w / 2, 'right': w}[align]),
                          int(y))
        return layer

    # A frame of the Frame tool: a click on it replaces the picture
    def photo(self, x, y, w, h, value, line, ellipse=False):
        group = Gimp.GroupLayer.new(self.image, 'Photo')
        self.image.insert_layer(group, None, 0)

        layer = Gimp.Layer.new(self.image, 'Empty Frame', w, h,
                               Gimp.ImageType.RGBA_IMAGE, 100,
                               Gimp.LayerMode.NORMAL)
        self.image.insert_layer(layer, group, 0)
        layer.set_offsets(x, y)
        Gimp.context_set_foreground(color(value))
        layer.edit_fill(Gimp.FillType.FOREGROUND)

        # hills and a sun, the usual sign for a picture
        s = min(w, h) * 0.16
        cx, cy = x + w / 2, y + h / 2
        replace, add = Gimp.ChannelOps.REPLACE, Gimp.ChannelOps.ADD
        self.image.select_polygon(replace, [cx - 1.5 * s, cy + s,
                                            cx - 0.5 * s, cy - 0.5 * s,
                                            cx + 0.5 * s, cy + s])
        self.image.select_polygon(add, [cx - 0.3 * s, cy + s,
                                        cx + 0.6 * s, cy - 0.1 * s,
                                        cx + 1.5 * s, cy + s])
        self.image.select_ellipse(add, cx + 0.5 * s, cy - s, 0.6 * s, 0.6 * s)
        Gimp.context_set_foreground(color(line))
        layer.edit_fill(Gimp.FillType.FOREGROUND)

        mask = group.create_mask(Gimp.AddMaskType.BLACK)
        group.add_mask(mask)
        if ellipse:
            self.image.select_ellipse(replace, x, y, w, h)
        else:
            self.image.select_rectangle(replace, x, y, w, h)
        mask.edit_fill(Gimp.FillType.WHITE)
        group.set_edit_mask(False)
        Gimp.Selection.none(self.image)

        group.attach_parasite(Gimp.Parasite.new(
            'gimpcraft-frame',
            Gimp.PARASITE_PERSISTENT | Gimp.PARASITE_UNDOABLE, b'1'))
        return group

    def save(self, category, name, resolution=72):
        folder = os.path.join(OUT, category)
        os.makedirs(folder, exist_ok=True)
        self.image.set_resolution(resolution, resolution)
        self.image.set_selected_layers([self.image.get_layers()[0]])

        path = os.path.join(folder, name)
        save_small(self.image, path + '.xcf')

        copy = self.image.duplicate()
        copy.flatten()
        scale = 360 / max(self.w, self.h)
        copy.scale(round(self.w * scale), round(self.h * scale))
        Gimp.file_save(Gimp.RunMode.NONINTERACTIVE, copy,
                       Gio.File.new_for_path(path + '.png'), None)
        copy.delete()
        self.image.delete()
        print('made', category, name)


# ---- Instagram posts ----

d = Design(SQUARE, '#ff6b4a')
d.circle(900, 930, 420, '#ffc93c')
d.photo(500, 470, 520, 520, '#ffe3a3', '#ff6b4a', ellipse=True)
d.text('SUMMER\nSALE', BLACK, 176, '#ffffff', 72, 64, spacing=-36)
d.rect(80, 560, 330, 200, '#3b1f4a', 'Badge', 28)
d.text('UP TO', BOLD, 36, '#ffc93c', 245, 584, 'center')
d.text('-50%', BLACK, 96, '#ffffff', 245, 624, 'center')
d.text('yourshop.com', BOLD, 38, '#3b1f4a', 80, 960)
d.save('instagram-post', 'summer-sale')

d = Design(SQUARE, '#f4ede4')
d.rect(0, 0, 40, 1080, '#c8553d')
d.text('“', BLACK, 420, '#c8553d', 100, 40)
d.text('Write a quote\nthat people want\nto share with\ntheir friends.', BOLD, 92,
       '#2d2a32', 120, 350, spacing=2)
d.rect(124, 850, 120, 8, '#c8553d', 'Line')
d.text('Name of the author', MEDIUM, 40, '#2d2a32', 120, 884)
d.save('instagram-post', 'quote')

d = Design(SQUARE, '#12372a')
d.photo(0, 0, 1080, 690, '#adbc9f', '#12372a')
d.rect(72, 620, 260, 104, '#fbfada', 'Label', 52)
d.text('NEW IN', BLACK, 44, '#12372a', 202, 644, 'center')
d.text('Name of\nthe product', BLACK, 92, '#fbfada', 72, 760, spacing=-14)
d.text('$49', BLACK, 120, '#adbc9f', 1008, 830, 'right')
d.text('Order in our shop or online', MEDIUM, 34, '#adbc9f', 72, 990)
d.save('instagram-post', 'new-product')

# ---- Stories ----

d = Design(STORY, '#4a2fbd')
d.circle(1000, 260, 420, '#6b4ff0')
d.circle(60, 1720, 360, '#6b4ff0')
d.text('NEW\nVIDEO', BEBAS, 380, '#ffffff', 540, 210, 'center', spacing=-60)
d.photo(70, 860, 940, 530, '#cfc4ff', '#4a2fbd')
d.circle(540, 1125, 92, '#ff4d6d', 'Play button')
d.polygon([514, 1078, 514, 1172, 594, 1125], '#ffffff', 'Play sign')
d.text('Title of your new video', BOLD, 64, '#ffffff', 540, 1446, 'center')
d.rect(290, 1620, 500, 120, '#ffffff', 'Button', 60)
d.text('Link in bio', BLACK, 52, '#4a2fbd', 540, 1647, 'center')
d.save('story', 'new-video')

d = Design(STORY, '#0b7a75')
d.circle(540, 560, 230, '#d7f9f1', 'Ring')
d.photo(340, 360, 400, 400, '#7bdcb5', '#0b7a75', ellipse=True)
d.text('Ask me\nanything', BLACK, 172, '#ffffff', 540, 850, 'center', spacing=-30)
d.rect(90, 1310, 900, 300, '#ffffff', 'Card', 44)
d.text('Put the question\nsticker here', BOLD, 60, '#0b7a75', 540, 1380, 'center')
d.text('@yourname', BOLD, 48, '#d7f9f1', 540, 1730, 'center')
d.save('story', 'questions')

d = Design(STORY, '#1b1b1e')
d.photo(0, 0, 1080, 1240, '#8d99ae', '#1b1b1e')
d.polygon([0, 1080, 1080, 960, 1080, 1920, 0, 1920], '#1b1b1e', 'Panel')
d.polygon([0, 1056, 1080, 936, 1080, 968, 0, 1088], '#ffd23f', 'Stripe')
d.text('GRAND\nOPENING', BEBAS, 300, '#ffffff', 72, 1110, spacing=-50)
d.text('Saturday, 14 June, 10 am', BOLD, 60, '#ffd23f', 76, 1650)
d.text('12 Main Street, Your City', MEDIUM, 48, '#ffffff', 76, 1740)
d.save('story', 'opening')

# ---- Thumbnails ----

d = Design(WIDE, '#ffd23f')
d.photo(500, 0, 780, 720, '#7fc8f8', '#1d3557')
d.polygon([0, 0, 690, 0, 540, 720, 0, 720], '#ffd23f', 'Panel')
d.polygon([690, 0, 722, 0, 572, 720, 540, 720], '#ffffff', 'Stripe')
d.text('7 DAYS\nIN PARIS', BEBAS, 236, '#1d3557', 44, 60, spacing=-40)
d.rect(48, 540, 400, 104, '#e63946', 'Label', 16)
d.text('TRAVEL VLOG', BLACK, 46, '#ffffff', 248, 565, 'center')
d.save('thumbnail', 'travel')

d = Design(WIDE, '#101820')
d.circle(1040, 360, 330, '#00c2a8')
d.photo(740, 60, 600, 600, '#c9fff4', '#101820', ellipse=True)
d.text('HOW TO\nSTART', BLACK, 138, '#ffffff', 48, 124, spacing=-30)
d.rect(52, 500, 520, 120, '#fee715', 'Label', 20)
d.text('STEP BY STEP', BLACK, 58, '#101820', 312, 528, 'center')
d.save('thumbnail', 'tutorial')

d = Design(WIDE, '#ffffff')
d.photo(0, 0, 634, 720, '#ffb4a2', '#b23a48')
d.photo(646, 0, 634, 720, '#a2d2ff', '#1d3557')
d.rect(0, 570, 634, 150, '#b23a48', 'Left label')
d.rect(646, 570, 634, 150, '#1d3557', 'Right label')
d.text('OPTION A', BLACK, 80, '#ffffff', 317, 594, 'center')
d.text('OPTION B', BLACK, 80, '#ffffff', 963, 594, 'center')
d.circle(640, 300, 124, '#ffffff', 'Ring')
d.circle(640, 300, 106, '#14213d', 'Circle')
d.text('VS', BLACK, 108, '#fca311', 640, 233, 'center')
d.save('thumbnail', 'comparison')

# ---- Posters, A3 with 150 dpi ----

d = Design(A3, '#f2542d')
for r, c in ((620, '#f5dfbb'), (510, '#0e9594'), (400, '#f5dfbb'),
             (310, '#562c2c')):
    d.circle(1060, 1500, r, c)
d.photo(800, 1240, 520, 520, '#f5dfbb', '#562c2c', ellipse=True)
d.text('LIVE\nMUSIC', BEBAS, 520, '#f5dfbb', 110, 20, spacing=-120)
d.rect(0, 2190, 1754, 290, '#562c2c', 'Panel')
d.text('FRIDAY 20 JUNE', BEBAS, 150, '#f5dfbb', 110, 2225)
d.text('8 pm, Name of the club', BOLD, 52, '#f5dfbb', 114, 2380)
d.text('FREE\nENTRY', BEBAS, 120, '#f2542d', 1640, 2215, 'right', spacing=-20)
d.save('poster', 'live-music', 150)

d = Design(A3, '#ffffff')
d.photo(0, 0, 1754, 1330, '#bcd4e6', '#14407a')
d.rect(0, 1240, 1180, 640, '#14407a', 'Panel')
d.rect(1180, 1240, 574, 90, '#ffb703', 'Accent')
d.text('Open\nday', BLACK, 280, '#ffffff', 110, 1240, spacing=-60)
d.text('17', BLACK, 300, '#14407a', 1467, 1370, 'center')
d.text('MAY', BLACK, 110, '#ffb703', 1467, 1690, 'center')
d.text('Come and see how we work,\nmeet the team and ask questions.', BOLD, 68,
       '#14407a', 114, 1970, spacing=10)
d.text('10 am to 4 pm, 12 Main Street, Your City', MEDIUM, 50, '#14407a',
       114, 2230)
d.rect(0, 2400, 1754, 80, '#ffb703', 'Footer')
d.save('poster', 'open-day', 150)

d = Design(A3, '#fff3d6')
for i in range(14):
    x, stripe = i * 1754 / 14, '#2a9d8f' if i % 2 else '#e76f51'
    d.polygon([x, 0, x + 126, 0, x + 126, 260, x, 260], stripe, 'Awning')
    d.circle(int(x + 63), 260, 63, stripe, 'Awning')
d.text('FLEA\nMARKET', BLACK, 350, '#264653', 877, 420, 'center', spacing=-80)
d.text('Clothes, books, toys and vintage finds', BOLD, 64, '#e76f51', 877, 1195,
       'center')
d.photo(110, 1340, 740, 620, '#f4a261', '#264653')
d.photo(904, 1340, 740, 620, '#8ecfc6', '#264653')
d.rect(110, 2050, 1534, 310, '#264653', 'Card', 40)
d.text('Sunday 7 September', BLACK, 104, '#fff3d6', 877, 2084, 'center')
d.text('9 am to 3 pm, Town Square', BOLD, 64, '#f4a261', 877, 2234, 'center')
d.save('poster', 'flea-market', 150)
