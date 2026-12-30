# What the templates of the Studio are drawn with. make-wedding-templates.py and
# make-social-templates.py read this file, it does not run alone.
"""exports: Page, the fonts, suits for a page: CARD, MENU ...
used_by: make-wedding-templates.py, make-social-templates.py
related: make-templates.py has Design, botanica.py draws the plants and frames
rules:   every text stays a text and every decoration is a layer of its own, so that people can change
         and move them. The page is one plain color, "Background" can change it.
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | studio templates | created
"""

import math
import os
import sys
import tempfile

_here = os.path.dirname(os.path.abspath(os.environ['MAKE_TEMPLATES']))
with open(os.path.join(_here, 'make-templates.py')) as _f:
    exec(_f.read().split('# ---- Instagram posts ----')[0])
sys.path.insert(0, _here)
import botanica
from botanica import Art, light, dark, mix, polar, smooth, wavy, scallop, notched, arch, rough_frame

GARAMOND, GARAMOND_IT = 'Cormorant Garamond Medium', 'Cormorant Garamond Medium Italic'
COPPER, BRUSH_SCRIPT, HAND = 'Pinyon Script Regular', 'Corinthia Bold', 'Caveat Medium'
EDIT, EDIT_IT, BODONI = 'Instrument Serif Regular', 'Instrument Serif Italic', 'Bodoni Moda Medium'
SANS, DECO, GLOOCK = 'Jost Medium', 'Poiret One Regular', 'Gloock Regular'
SOFT, SOFT_IT = 'Fraunces Black', 'Fraunces Light Italic'
GROT, GROT_TEXT, ANTON, PUFF = ('Bricolage Grotesque ExtraBold', 'Bricolage Grotesque Medium',
                                'Anton Regular', 'DynaPuff Bold')

# 300 dpi
CARD, WIDE_CARD = (1500, 2100), (2100, 1500)            # 5 x 7 inches
MENU, SMALL, PLACE = (1200, 2700), (1650, 1275), (1050, 600)
SIGN = (1800, 2400)                                     # 60 x 80 cm at 76 dpi
POST, STORY_PAGE, POSTER = (1080, 1350), (1080, 1920), (1754, 2480)

MARGIN = 40


class Page(Design):
    seed = 0

    # maxw: the text gets smaller until it fits. letters, spacing: parts of the size
    def words(self, text, font_name, size, value, x, y, align='center', maxw=None, letters=0.0, spacing=0.0,
              turn=0):
        while True:
            layer = self.text(text, font_name, size, value, x, y, align, spacing * size, letters * size)
            if not maxw or layer.get_width() <= maxw:
                break
            self.image.remove_layer(layer)
            size *= 0.97
        if turn:
            layer = layer.transform_rotate(math.radians(turn), True, 0, 0)
        return layer

    # lines: (text, font, size, color, letters, space below). Returns where the next one would start
    # until: the last line ends there, the space goes where there is space already
    def stack(self, x, y, lines, align='center', maxw=None, until=None):
        layers = []
        for text, font_name, size, value, letters, below in lines:
            layer = self.words(text, font_name, size, value, x, y, align, maxw, letters)
            layers.append(layer)
            y += layer.get_height() + below
        if until:
            gaps = [max(0, line[5] - 8) for line in lines[:-1]]
            room = until - (y - lines[-1][5])
            moved = 0.0
            for layer, gap in zip(layers[1:], gaps):
                moved += room * gap / max(1, sum(gaps))
                _, lx, ly = layer.get_offsets()
                layer.set_offsets(lx, int(ly + moved))
            y = until
        return y

    # As wide as that, whatever the letters are.
    def fit(self, text, font_name, value, x, y, w, letters=0.0):
        layer = self.words(text, font_name, 200, value, x, y, 'left', letters=letters)
        size = 200 * w / layer.get_width()
        self.image.remove_layer(layer)
        return self.words(text, font_name, size, value, x, y, 'left', letters=letters)

    # draw gets an Art which is as large as the page
    def art(self, name, draw, hand=2.0, seed=None):
        Page.seed += 1
        drawing = Art(self.w, self.h, seed or Page.seed, hand)
        draw(drawing)
        with tempfile.NamedTemporaryFile(suffix='.svg', delete=False, mode='w') as f:
            f.write(drawing.svg(MARGIN))
        procedure = Gimp.get_pdb().lookup_procedure('file-svg-load')
        config = procedure.create_config()
        config.set_property('run-mode', Gimp.RunMode.NONINTERACTIVE)
        config.set_property('file', Gio.File.new_for_path(f.name))
        config.set_property('width', self.w + 2 * MARGIN)
        config.set_property('height', self.h + 2 * MARGIN)
        result = procedure.run(config)
        os.unlink(f.name)
        loaded = next(v for v in (result.index(i) for i in range(result.length()))
                      if isinstance(v, Gimp.Image))
        layer = Gimp.Layer.new_from_drawable(loaded.get_layers()[0], self.image)
        loaded.delete()
        self.image.insert_layer(layer, None, 0)
        layer.set_name(name)
        layer.set_offsets(-MARGIN, -MARGIN)
        # a drawing, not a photo: GIMP_PHOTO_JOB_STICKER in the app
        layer.attach_parasite(Gimp.Parasite.new(
            'gimpcraft-photo-job', Gimp.PARASITE_PERSISTENT | Gimp.PARASITE_UNDOABLE, b'sticker\0'))
        # without the empty border, for the handles
        self.image.select_item(Gimp.ChannelOps.REPLACE, layer)
        _, some, x1, y1, x2, y2 = Gimp.Selection.bounds(self.image)
        Gimp.Selection.none(self.image)
        if some:
            layer.resize(x2 - x1, y2 - y1, -MARGIN - x1, -MARGIN - y1)
            # frames and backgrounds must not be dragged away by accident
            if x2 - x1 > 0.84 * self.w and y2 - y1 > 0.7 * self.h:
                layer.set_lock_position(True)
        return layer

    def frame(self, d, value, width, name='Frame', fill='none'):
        return self.art(name, lambda a: a.path(d, fill, value, width), 0)

    def rule(self, x, y, w, value, thick=3):
        return self.rect(int(x - w / 2), int(y), int(w), int(thick), value, 'Line')


    # with REVIEW set to a folder: also a larger picture of it, to look at the details
    def save(self, category, name, resolution=72):
        if 'REVIEW' in os.environ:
            copy = self.image.duplicate()
            copy.flatten()
            scale = 1000 / max(self.w, self.h)
            copy.scale(round(self.w * scale), round(self.h * scale))
            Gimp.file_save(Gimp.RunMode.NONINTERACTIVE, copy, Gio.File.new_for_path(
                os.path.join(os.environ['REVIEW'], name + '.png')), None)
            copy.delete()
        super().save(category, name, resolution)


def only(name):
    return name in os.environ.get('ONLY', name).split(',')
