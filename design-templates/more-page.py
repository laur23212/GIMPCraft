# What make-more-templates.py is drawn with, on top of studio-page.py. It does not run alone.
"""exports: Board, more fonts, more sizes, and all of things.py
used_by: make-more-templates.py
rules:   ink() places what one sees of a text and not its box, so lines can touch and overlap on purpose
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | more templates | created
"""

import lzma
import os
import re

with open(os.path.join(os.path.dirname(os.path.abspath(os.environ['MAKE_TEMPLATES'])), 'studio-page.py')) as _f:
    exec(_f.read())
from things import *
import scenes

ABRIL, ARCADE, VIBES, GOTHIC = 'Abril Fatface Regular', 'Bungee Regular', 'Great Vibes Regular', 'League Gothic Regular'
PLAY, PLAY_IT, SAIRA = 'Playfair Display Medium', 'Playfair Display Black Italic', 'Saira ExtraCondensed Bold'
SPACE, ROMAN, SURF = 'Space Grotesk Bold', 'Cinzel Medium', 'Pacifico Regular'
BALOO, SPEED, GROOVY = 'Baloo 2 ExtraBold', 'Barlow Condensed Black Italic', 'Sansita Swashed Black'
TYPED, SLAB, BLACKLETTER = 'Courier Prime Bold', 'Alfa Slab One Regular', 'Grenze Gotisch Bold'

THUMB, SLIDE, LOGO, PAGE_A4 = (1280, 720), (1920, 1080), (1080, 1080), (1654, 2339)   # A4 at 200 dpi
WIDE_A4, VISIT = (2339, 1654), (1050, 600)


# As NAME.xcf.xz, a tenth of the size
def save_small(image, path):
    Gimp.file_save(Gimp.RunMode.NONINTERACTIVE, image, Gio.File.new_for_path(path), None)
    with open(path, 'rb') as file, open(path + '.xz', 'wb') as small:
        small.write(lzma.compress(file.read(), preset=9 | lzma.PRESET_EXTREME))
    os.remove(path)


class Board(Page):
    def _seen(self, layer):
        self.image.select_item(Gimp.ChannelOps.REPLACE, layer)
        _, some, x1, y1, x2, y2 = Gimp.Selection.bounds(self.image)
        Gimp.Selection.none(self.image)
        return (x1, y1, x2, y2) if some else (0, 0, 1, 1)

    # x: the left edge, the middle or the right edge, as align says. y: the top, the middle or the foot, as v says
    # shadow: see there. fit: exactly as wide as that. maxw: not wider than that. tall: exactly as high as that
    def ink(self, text, font_name, size, value, x, y, align='center', v='top', fit=None, maxw=None, tall=None, letters=0.0,
            spacing=0.0, turn=0, shadow=None):
        # letters may be cut off outside of the page, so it is measured small and in the middle
        layer = self.words(text, font_name, 60, value, self.w / 2, self.h / 2, align, letters=letters, spacing=spacing)
        x1, y1, x2, y2 = self._inside(layer)
        self.image.remove_layer(layer)
        wide, high = (x2 - x1) / 60, (y2 - y1) / 60
        if fit:
            size = fit / wide
        elif tall:
            size = tall / high
        if maxw:
            size = min(size, maxw / wide)
        layer = self.words(text, font_name, size, value, self.w / 2, self.h / 2, align, letters=letters, spacing=spacing)
        # where the letters are inside of the layer, measured again at the full size
        big = self._inside(layer)
        w, h = big[2] - big[0], big[3] - big[1]
        nx = x - {'left': 0, 'center': w / 2, 'right': w}[align] - big[0]
        ny = y - {'top': 0, 'middle': h / 2, 'foot': h}[v] - big[1]
        layer.set_offsets(int(round(nx)), int(round(ny)))
        if turn:
            layer = layer.transform_rotate(math.radians(turn), True, 0, 0)
        if shadow:
            self.shadow(layer, *shadow)
        self.last = (nx + big[0], ny + big[1], nx + big[2], ny + big[3])
        self.crowded(text)
        return layer

    # Says where a text lies over another one or leaves the page. For whoever draws the templates
    def crowded(self, text):
        x1, y1, x2, y2 = self.last
        boxes = self.__dict__.setdefault('_texts', [])
        if os.environ.get('CROWDED'):
            if x1 < 0 or y1 < 0 or x2 > self.w or y2 > self.h:
                print('crowded: %r leaves the page' % text[:30])
            for other, (u1, v1, u2, v2) in boxes:
                wide, high = min(x2, u2) - max(x1, u1), min(y2, v2) - max(y1, v1)
                if wide > 4 and high > 4:
                    print('crowded: %r and %r by %d x %d' % (text[:30], other[:30], wide, high))
        boxes.append((text, self.last))

    # An effect of the layer, so it follows when somebody writes something else
    def shadow(self, layer, dx, dy, value, blur=0.0, opacity=1.0, grow=0.0):
        effect = Gimp.DrawableFilter.new(layer, 'gegl:dropshadow', 'Shadow')
        config = effect.get_config()
        for key, v in (('x', dx), ('y', dy), ('radius', blur), ('grow-radius', grow), ('color', color(value)), ('opacity', opacity)):
            config.set_property(key, v)
        effect.update()
        layer.append_filter(effect)
        return layer

    # One of the title styles of the Text page, as an effect: the text can still be written anew. look: as in
    # gimptitlestyle.h, without the beginning
    def dress(self, layer, look):
        with open(os.path.join(_here, '..', 'app', 'operations', 'gimptitlestyle.h')) as f:
            looks = re.findall(r'GIMP_TITLE_STYLE_(\w+),', f.read())
        size, _ = layer.get_font_size()
        effect = Gimp.DrawableFilter.new(layer, 'gimp:title-style', look.replace('_', ' ').capitalize())
        config = effect.get_config()
        config.set_property('style', looks.index(look))
        config.set_property('size', float(size))
        effect.update()
        layer.append_filter(effect)
        return layer

    # x1, y1, x2, y2 of the letters in their layer
    def _inside(self, layer):
        copy = Gimp.Image.new(layer.get_width(), layer.get_height(), Gimp.ImageBaseType.RGB)
        copy.undo_disable()
        twin = Gimp.Layer.new_from_drawable(layer, copy)
        copy.insert_layer(twin, None, 0)
        twin.set_offsets(0, 0)
        copy.select_item(Gimp.ChannelOps.REPLACE, twin)
        _, some, x1, y1, x2, y2 = Gimp.Selection.bounds(copy)
        copy.delete()
        return (x1, y1, x2, y2) if some else (0, 0, 1, 1)

    # Lines below each other, each (text, font, size, color, letters, space to the next one). Returns where it ends
    def lines(self, x, y, rows, align='center', maxw=None):
        for text, font_name, size, value, letters, below in rows:
            self.ink(text, font_name, size, value, x, y, align, letters=letters, maxw=maxw)
            y = self.last[3] + below
        return y

    # A photo with a border, as from an instant camera
    def polaroid(self, scene, x, y, w, h, border=26, foot=96, paper='#fffdf8', seed=1, focus=(.5, .5)):
        self.art('Paper', lambda a: (shade(a, x - border, y - border, w + 2 * border, h + border + foot),
                                     box(a, x - border, y - border, w + 2 * border, h + border + foot, paper)), 0)
        return self.picture(scene, x, y, w, h, seed=seed, focus=focus)

    def _drawing(self, a, margin=0):
        """The picture that an Art makes, as a layer of its own image"""
        with tempfile.NamedTemporaryFile(suffix='.svg', delete=False, mode='w') as f:
            f.write(a.svg(margin))
        procedure = Gimp.get_pdb().lookup_procedure('file-svg-load')
        config = procedure.create_config()
        config.set_property('run-mode', Gimp.RunMode.NONINTERACTIVE)
        config.set_property('file', Gio.File.new_for_path(f.name))
        config.set_property('width', a.w + 2 * margin)
        config.set_property('height', a.h + 2 * margin)
        result = procedure.run(config)
        os.unlink(f.name)
        return next(v for v in (result.index(i) for i in range(result.length())) if isinstance(v, Gimp.Image))

    # A frame of the Frame tool with a drawn picture in it: a click on it puts a photo there
    # shape: rect, ellipse, arch, a number for round corners, or a list of corners. border: width, color
    def picture(self, scene, x, y, w, h, shape='rect', border=None, seed=1, focus=(.5, .5), gray=False):
        x, y, w, h = int(x), int(y), int(w), int(h)
        def select():
            op, i = Gimp.ChannelOps.REPLACE, self.image
            if shape == 'ellipse':
                i.select_ellipse(op, x, y, w, h)
            elif shape == 'arch':
                i.select_ellipse(op, x, y, w, w)
                i.select_rectangle(Gimp.ChannelOps.ADD, x, y + w / 2, w, h - w / 2)
            elif isinstance(shape, list):
                i.select_polygon(op, [v for p in shape for v in p])
            elif isinstance(shape, (int, float)):
                i.select_round_rectangle(op, x, y, w, h, shape, shape)
            else:
                i.select_rectangle(op, x, y, w, h)
        if border:
            select()
            Gimp.Selection.grow(self.image, border[0])
            self._fill_selection(border[1], 'Border')
        group = Gimp.GroupLayer.new(self.image, 'Photo')
        self.image.insert_layer(group, None, 0)
        if scene in scenes.SCENES:
            loaded = self._drawing(scenes.draw_scene(scene, w, h, seed))
        else:
            loaded = self._photo(scene, w, h, focus, gray)
        layer = Gimp.Layer.new_from_drawable(loaded.get_layers()[0], self.image)
        loaded.delete()
        self.image.insert_layer(layer, group, 0)
        layer.set_offsets(x, y)
        if scene not in scenes.SCENES:
            self.outside().append(layer)
        layer.set_name('Picture')
        mask = group.create_mask(Gimp.AddMaskType.BLACK)
        group.add_mask(mask)
        select()
        mask.edit_fill(Gimp.FillType.WHITE)
        group.set_edit_mask(False)
        Gimp.Selection.none(self.image)
        group.attach_parasite(Gimp.Parasite.new('gimpcraft-frame', Gimp.PARASITE_PERSISTENT | Gimp.PARASITE_UNDOABLE, b'1'))
        return group

    # A picture of photos/prints. value: all of the ink gets this color
    def print_(self, name, x, y, w, value=None):
        layer = Gimp.file_load_layer(Gimp.RunMode.NONINTERACTIVE, self.image,
                                     Gio.File.new_for_path(os.path.join(_here, 'photos', 'prints', name + '.png')))
        self.image.insert_layer(layer, None, 0)
        layer.set_name(name.replace('-', ' ').capitalize())
        if w != layer.get_width():
            layer.scale(int(w), int(w * layer.get_height() / layer.get_width()), False)
        layer.set_offsets(int(x), int(y))
        if value:
            layer.set_lock_alpha(True)
            Gimp.context_set_foreground(color(value))
            Gimp.Selection.none(self.image)
            layer.edit_fill(Gimp.FillType.FOREGROUND)
            layer.set_lock_alpha(False)
        layer.attach_parasite(Gimp.Parasite.new('gimpcraft-photo-job', Gimp.PARASITE_PERSISTENT | Gimp.PARASITE_UNDOABLE, b'sticker\0'))
        self.outside().append(layer)
        return layer

    # What reaches out of the page is only weight
    def crop(self, layer, x1=0, y1=0, x2=None, y2=None):
        _, x, y = layer.get_offsets()
        a, b = max(x, x1), max(y, y1)
        c, d = min(x + layer.get_width(), x2 or self.w), min(y + layer.get_height(), y2 or self.h)
        layer.resize(c - a, d - b, x - a, y - b)
        return layer

    # A rough surface, as an effect: it takes no room in the file. Of the background if no layer is given
    def grain(self, amount=.07, layer=None):
        layer = layer or self.image.get_layers()[-1]
        effect = Gimp.DrawableFilter.new(layer, 'gegl:noise-rgb', 'Grain')
        config = effect.get_config()
        for key, v in (('correlated', False), ('independent', False), ('linear', False), ('gaussian', True), ('red', amount), ('green', amount), ('blue', amount), ('alpha', 0.0)):
            try:
                config.set_property(key, v)
            except TypeError as error:
                print('grain', key, error)
        effect.update()
        layer.append_filter(effect)

    # ---- real photos. Where they come from is in pictures/SOURCES.md
    # They would make the files heavy, so they are saved next to them, as JPEG and WebP. The layer only keeps its place,
    # and the name of its file in a parasite: the app puts the picture there when somebody opens the template.

    def outside(self):
        if not hasattr(self, '_outside'):
            self._outside = []
        return self._outside

    def _open(self, name):
        folder = os.environ['PHOTOS']
        for ending in ('.png', '.jpg', '.webp'):
            path = os.path.join(folder, name + ending)
            if os.path.exists(path):
                loaded = Gimp.file_load(Gimp.RunMode.NONINTERACTIVE, Gio.File.new_for_path(path))
                loaded.undo_disable()
                return loaded
        raise ValueError('no photo ' + name)

    # As large as w, h, without empty places. focus: what stays in view, 0 is left or up
    def _photo(self, name, w, h, focus=(.5, .5), gray=False):
        loaded = self._open(name)
        k = max(w / loaded.get_width(), h / loaded.get_height())
        loaded.scale(max(w, round(loaded.get_width() * k)), max(h, round(loaded.get_height() * k)))
        loaded.crop(w, h, int((loaded.get_width() - w) * focus[0]), int((loaded.get_height() - h) * focus[1]))
        if gray:
            loaded.get_layers()[0].desaturate(Gimp.DesaturateMode.LUMINANCE)
        return loaded

    # A thing cut out of a photo. gray: without color. value: in the shades of this color
    # levels: black and white points and the gamma, 0 to 1. turn: degrees
    def place(self, name, x, y, w, gray=False, levels=None, flip=False, turn=0, shadow=None):
        loaded = self._open(name)
        source = loaded.get_layers()[0]
        k = w / loaded.get_width()
        loaded.scale(round(w), round(loaded.get_height() * k))
        if gray:
            source.desaturate(Gimp.DesaturateMode.LUMINANCE)
        if levels:
            source.levels(Gimp.HistogramChannel.VALUE, levels[0], levels[1], True, levels[2], 0.0, 1.0, True)
        layer = Gimp.Layer.new_from_drawable(source, self.image)
        loaded.delete()
        self.image.insert_layer(layer, None, 0)
        layer.set_name(name.replace('-', ' ').capitalize())
        layer.set_offsets(round(x), round(y))
        if flip:
            layer = layer.transform_flip_simple(Gimp.OrientationType.HORIZONTAL, True, 0)
        if turn:
            layer = layer.transform_rotate(math.radians(turn), True, 0, 0)
        self.crop(layer)
        layer.attach_parasite(Gimp.Parasite.new('gimpcraft-photo-job', Gimp.PARASITE_PERSISTENT | Gimp.PARASITE_UNDOABLE, b'sticker\0'))
        if shadow:
            self.shadow(layer, *shadow)
        self.outside().append(layer)
        return layer

    # The whole page is one photo
    def full(self, name, focus=(.5, .5), gray=False):
        loaded = self._photo(name, self.w, self.h, focus, gray)
        layer = Gimp.Layer.new_from_drawable(loaded.get_layers()[0], self.image)
        loaded.delete()
        self.image.insert_layer(layer, None, 0)
        layer.set_name('Photo')
        layer.set_lock_position(True)
        self.outside().append(layer)
        return layer

    # An old painting of a flower, by F. Edward Hulme
    def hulme(self, name, x, y, tall, flip=False, turn=0):
        loaded = self._open(os.path.join('hulme', name))
        w = tall * loaded.get_width() / loaded.get_height()
        loaded.delete()
        return self.place(os.path.join('hulme', name), x - w / 2, y - tall, w, flip=flip, turn=turn)

    def save(self, category, name, resolution=72):
        self.image.set_resolution(resolution, resolution)
        path = os.path.join(OUT, category, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        for folder, size in ((os.environ.get('REVIEW'), 1000), (os.path.dirname(path), 360)):
            if not folder:
                continue
            copy = self.image.duplicate()
            copy.flatten()
            scale = size / max(self.w, self.h)
            copy.scale(round(self.w * scale), round(self.h * scale))
            Gimp.file_save(Gimp.RunMode.NONINTERACTIVE, copy, Gio.File.new_for_path(os.path.join(folder, name + '.png')), None)
            copy.delete()
        pictures = os.path.join(OUT, 'pictures')
        os.makedirs(pictures, exist_ok=True)
        for number, layer in enumerate(self.outside(), 1):
            clear = name_ = None
            single = Gimp.Image.new(layer.get_width(), layer.get_height(), Gimp.ImageBaseType.RGB)
            single.undo_disable()
            twin = Gimp.Layer.new_from_drawable(layer, single)
            for effect in twin.get_filters():
                effect.delete()
            twin.set_lock_position(False)
            single.insert_layer(twin, None, 0)
            twin.set_offsets(0, 0)
            twin.set_visible(True)
            single.select_item(Gimp.ChannelOps.REPLACE, twin)
            _, some, x1, y1, x2, y2 = Gimp.Selection.bounds(single)
            _, mean, _d, _m, _p, _c, share = twin.histogram(Gimp.HistogramChannel.ALPHA, 0.0, 0.99) if twin.has_alpha() else (0, 0, 0, 0, 0, 0, 0)
            Gimp.Selection.none(single)
            clear = share > 0.0005
            name_ = '%s-%d.%s' % (name, number, 'webp' if clear else 'jpg')
            if not clear:
                single.flatten()
            procedure = Gimp.get_pdb().lookup_procedure('file-webp-export' if clear else 'file-jpeg-export')
            config = procedure.create_config()
            config.set_property('run-mode', Gimp.RunMode.NONINTERACTIVE)
            config.set_property('image', single)
            config.set_property('file', Gio.File.new_for_path(os.path.join(pictures, name_)))
            config.set_property('quality', 82.0 if clear else 0.82)
            for key in ('include-exif', 'include-xmp', 'include-iptc', 'include-thumbnail', 'include-color-profile'):
                try:
                    config.set_property(key, False)
                except TypeError:
                    pass
            procedure.run(config)
            single.delete()
            layer.fill(Gimp.FillType.TRANSPARENT) if layer.has_alpha() else layer.fill(Gimp.FillType.WHITE)
            layer.attach_parasite(Gimp.Parasite.new('gimpcraft-picture', Gimp.PARASITE_PERSISTENT, name_.encode() + b'\0'))
        self.image.set_selected_layers([self.image.get_layers()[0]])
        save_small(self.image, path + '.xcf')
        self.image.delete()
