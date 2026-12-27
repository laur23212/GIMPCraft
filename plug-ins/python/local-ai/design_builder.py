#   This program is free software: you can redistribute it and/or modify
#   it under the terms of the GNU General Public License as published by
#   the Free Software Foundation; either version 3 of the License, or
#   (at your option) any later version.
#
#   This program is distributed in the hope that it will be useful,
#   but WITHOUT ANY WARRANTY; without even the implied warranty of
#   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#   GNU General Public License for more details.
#
#   You should have received a copy of the GNU General Public License
#   along with this program.  If not, see <https://www.gnu.org/licenses/>.

"""Draws an arranged design as a GIMP image that can be edited.

exports: measure, build, preview, readable_file, colors_of
used_by: create_ai.py, design_jobs.py
rules:   the preview and the finished image come from the same code, so what a person chooses is
         what they get. Pictures are frames of the Frame tool: a click on them puts in another one.
         Texts stay texts. Only on the main thread, as everything that calls GIMP.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import hashlib
import os

import gi
gi.require_version('Gimp', '3.0')
gi.require_version('Gegl', '0.4')
gi.require_version('GdkPixbuf', '2.0')
from gi.repository import GdkPixbuf, Gegl, Gimp, Gio, GLib

import design_layouts as dl

def _(message): return GLib.dgettext(None, message)

FRAME = 'gimpcraft-frame'       # app/tools/gimpframetool.c
FOCUS = 0.2                     # what is cut off: more below than above, where faces are

_fonts, _extents, _pixbufs = {}, {}, {}


# ---- Fonts ------------------------------------------------------------------

def _font(name):
    if name not in _fonts:
        _fonts[name] = Gimp.Font.get_by_name(name) or Gimp.context_get_font()
    return _fonts[name]


def _extent(text, name):
    """(width, height, ascent) at a font size of 1"""
    key = (text, name)
    if key not in _extents:
        _ok, width, height, ascent, _descent = Gimp.text_get_extents_font(text, 500, _font(name))
        _extents[key] = (width / 500, height / 500, ascent / 500)
    return _extents[key]


def measure(text, name):
    return _extent(text, name)[0] if text.strip() else 0


# ---- Pictures ---------------------------------------------------------------

def readable_file(path, cache):
    """path, or a PNG copy of it when GdkPixbuf cannot read it, like for RAW and XCF files"""
    if GdkPixbuf.Pixbuf.get_file_info(path)[0]:
        return path
    stamp = '%s %s' % (os.path.abspath(path), os.path.getmtime(path))
    copy = os.path.join(cache, hashlib.sha256(stamp.encode()).hexdigest()[:24] + '.png')
    if not os.path.isfile(copy):
        os.makedirs(cache, exist_ok=True)
        image = Gimp.file_load(Gimp.RunMode.NONINTERACTIVE, Gio.File.new_for_path(path))
        try:
            image.flatten()
            Gimp.file_save(Gimp.RunMode.NONINTERACTIVE, image, Gio.File.new_for_path(copy), None)
        finally:
            image.delete()
    return copy


def _cover(path, width, height):
    """The picture, just large enough to cover width x height"""
    key = (path, width, height)
    if key not in _pixbufs:
        whole = GdkPixbuf.Pixbuf.new_from_file(path)
        whole = whole.apply_embedded_orientation() or whole
        scale = max(width / whole.get_width(), height / whole.get_height())
        _pixbufs[key] = whole.scale_simple(max(width, round(whole.get_width() * scale)),
                                           max(height, round(whole.get_height() * scale)),
                                           GdkPixbuf.InterpType.HYPER if scale < 1 else GdkPixbuf.InterpType.BILINEAR)
        while len(_pixbufs) > 24:
            _pixbufs.pop(next(iter(_pixbufs)))
    return _pixbufs[key]


def colors_of(path, count=5):
    """[(share, '#rrggbb')], the main colors of a picture"""
    small = GdkPixbuf.Pixbuf.new_from_file_at_scale(path, 64, 64, False)
    data, stride, channels = small.get_pixels(), small.get_rowstride(), small.get_n_channels()
    boxes = [[tuple(data[y * stride + x * channels + c] for c in range(3)) for y in range(64) for x in range(64)]]
    while len(boxes) < count:
        # Median cut: the box with the most different colors is cut in two
        def spread(box):
            return max((max(p[c] for p in box) - min(p[c] for p in box)) * len(box) ** 0.5 for c in range(3))
        box = max(boxes, key=spread)
        channel = max(range(3), key=lambda c: max(p[c] for p in box) - min(p[c] for p in box))
        box = sorted(box, key=lambda p: p[channel])
        middle = len(box) // 2
        if box[0][channel] == box[-1][channel]:
            break
        boxes = [other for other in boxes if set(other) != set(box) or len(other) != len(box)]
        boxes += [box[:middle], box[middle:]]
    return [(len(box) / 4096, '#%02x%02x%02x' % tuple(sum(p[c] for p in box) // len(box) for c in range(3)))
            for box in boxes]


# ---- Layers -----------------------------------------------------------------

class _Builder:
    def __init__(self, width, height, files):
        self.files = files
        self.image = Gimp.Image.new(width, height, Gimp.ImageBaseType.RGB)
        self.image.undo_disable()

    # The "legacy" modes mix colors as design_layouts.py does. In linear light, which the others use, a
    # black shade would hardly be seen and light words on it could not be read.
    NORMAL, MULTIPLY, SCREEN, COLOR = (Gimp.LayerMode.NORMAL_LEGACY, Gimp.LayerMode.MULTIPLY_LEGACY,
                                       Gimp.LayerMode.SCREEN_LEGACY, Gimp.LayerMode.HSL_COLOR_LEGACY)

    @staticmethod
    def _box(item):
        x, y = round(item['x']), round(item['y'])
        return x, y, max(1, round(item['x'] + item['width']) - x), max(1, round(item['y'] + item['height']) - y)

    def _layer(self, name, box, color, parent=None, mode=Gimp.LayerMode.NORMAL, opacity=100):
        layer = Gimp.Layer.new(self.image, name, box[2], box[3], Gimp.ImageType.RGBA_IMAGE, opacity, mode)
        layer.fill(Gimp.FillType.TRANSPARENT)
        self.image.insert_layer(layer, parent, 0)
        layer.set_offsets(box[0], box[1])
        if color:
            Gimp.context_set_foreground(Gegl.Color.new(color))
            layer.edit_fill(Gimp.FillType.FOREGROUND)
        return layer

    def rect(self, item):
        box = self._box(item)
        if 'shade' not in item:
            self._layer(_(item['name']), box, item['color'], opacity=item.get('opacity', 100),
                        mode=self.NORMAL if 'opacity' in item else Gimp.LayerMode.NORMAL)
            return
        layer = self._layer(_(item['name']), box, None, opacity=100 * item['shade'], mode=self.NORMAL)
        Gimp.context_set_foreground(Gegl.Color.new(item['color']))
        Gimp.context_set_gradient_fg_transparent()
        Gimp.context_set_gradient_reverse(False)
        layer.edit_gradient_fill(Gimp.GradientType.LINEAR, 0, False, 1, 0, True, 0, box[3], 0, 0)

    def ellipse(self, item):
        layer = self._layer(_(item['name']), self._box(item), None)
        self.image.select_ellipse(Gimp.ChannelOps.REPLACE, item['x'], item['y'], item['width'], item['height'])
        Gimp.context_set_foreground(Gegl.Color.new(item['color']))
        layer.edit_fill(Gimp.FillType.FOREGROUND)
        Gimp.Selection.none(self.image)

    def _outline(self, outlines):
        Gimp.Selection.none(self.image)
        for line in outlines:
            self.image.select_polygon(Gimp.ChannelOps.ADD, [value for point in line for value in point])

    def polygon(self, item):
        layer = self._layer(_(item['name']), self._box(item), None, opacity=item.get('opacity', 100),
                            mode=self.NORMAL if 'opacity' in item else Gimp.LayerMode.NORMAL)
        self._outline(item['outlines'])
        Gimp.context_set_foreground(Gegl.Color.new(item['color']))
        layer.edit_fill(Gimp.FillType.FOREGROUND)
        Gimp.Selection.none(self.image)

    def picture(self, item):
        x, y, w, h = self._box(item)
        group = Gimp.GroupLayer.new(self.image, _(item['name']))
        self.image.insert_layer(group, None, 0)
        path = self.files[item['number']] if item['number'] < len(self.files) else None
        if path:
            pixbuf = _cover(path, w, h)
            layer = Gimp.Layer.new_from_pixbuf(self.image, _(item['name']), pixbuf, 100,
                                               Gimp.LayerMode.NORMAL, 0, 0)
            self.image.insert_layer(layer, group, 0)
            layer.set_offsets(x - round((pixbuf.get_width() - w) / 2),
                              y - round((pixbuf.get_height() - h) * FOCUS))
        else:
            self._empty(group, item, (x, y, w, h))

        mask = group.create_mask(Gimp.AddMaskType.BLACK)
        group.add_mask(mask)
        replace, add = Gimp.ChannelOps.REPLACE, Gimp.ChannelOps.ADD
        if item['shape'] == 'arch':
            top = min(w, 2 * h)
            self.image.select_ellipse(replace, x, y, w, top)
            self.image.select_rectangle(add, x, y + top / 2, w, h - top / 2)
        elif item['shape'] == 'circle':
            self.image.select_ellipse(replace, x, y, w, h)
        elif item['shape'] == 'outline':
            self._outline(item['outlines'])
        elif item['shape'] == 'windows':
            Gimp.Selection.none(self.image)
            for left, top, width, height in item['windows']:
                self.image.select_rectangle(add, round(left), round(top), max(1, round(width)), max(1, round(height)))
        else:
            self.image.select_rectangle(replace, x, y, w, h)
        mask.edit_fill(Gimp.FillType.WHITE)
        group.set_edit_mask(False)
        Gimp.Selection.none(self.image)
        group.attach_parasite(Gimp.Parasite.new(
            FRAME, Gimp.PARASITE_PERSISTENT | Gimp.PARASITE_UNDOABLE, b'1'))

    def _empty(self, group, item, box):
        """The sign for a picture, as in the templates: a click puts one in"""
        layer = self._layer(_("Empty Frame"), box, item['color'], group)
        x, y, w, h = box
        s, cx, cy = min(w, h) * 0.12, x + w / 2, y + h / 2
        replace, add = Gimp.ChannelOps.REPLACE, Gimp.ChannelOps.ADD
        self.image.select_polygon(replace, [cx - 1.5 * s, cy + s, cx - 0.5 * s, cy - 0.5 * s, cx + 0.5 * s, cy + s])
        self.image.select_polygon(add, [cx - 0.3 * s, cy + s, cx + 0.6 * s, cy - 0.1 * s, cx + 1.5 * s, cy + s])
        self.image.select_ellipse(add, cx + 0.5 * s, cy - s, 0.6 * s, 0.6 * s)
        Gimp.context_set_foreground(Gegl.Color.new(item['line']))
        layer.edit_fill(Gimp.FillType.FOREGROUND)
        Gimp.Selection.none(self.image)

    def tint(self, item):
        """Three layers over the picture, so that it also works for another picture"""
        box = self._box(item)
        name = _(item['name'])
        self._layer(name, box, '#808080', mode=self.COLOR)
        self._layer(name, box, item['light'], mode=self.MULTIPLY)
        # screen adds the dark color where the picture is black
        self._layer(name, box, item['dark'], mode=self.SCREEN)

    def text(self, item):
        if not item['text'].strip():
            return
        size = item['size']
        _width, height, ascent = _extent('Hg', item['font'])
        layer = Gimp.TextLayer.new(self.image, item['text'], _font(item['font']), size, Gimp.Unit.pixel())
        self.image.insert_layer(layer, None, 0)
        layer.set_name(_(item['name']))
        layer.set_color(Gegl.Color.new(item['color']))
        if '\n' in item['text']:
            layer.set_line_spacing(item['line'] - height * size)
        layer.set_justification({'left': Gimp.TextJustification.LEFT, 'center': Gimp.TextJustification.CENTER,
                                 'right': Gimp.TextJustification.RIGHT}[item['align']])
        shift = {'left': 0, 'center': 0.5, 'right': 1}[item['align']] * layer.get_width()
        layer.set_offsets(round(item['x'] - shift), round(item['y'] + item['cap'] - ascent * size))


def build(design, scale=1.0):
    """The image of a design:

    {'format', 'layout', 'palette' (an id or an entry), 'lettering', 'words': {...}, 'files': [path]}
    """
    _id, _name, width, height, resolution = dl.find(dl.FORMATS, design.get('format'))
    width, height = round(width * scale), round(height * scale)
    palette = design.get('palette')
    if not isinstance(palette, (tuple, list)):
        palette = dl.find(dl.PALETTES, palette)
    files = [path for path in design.get('files') or [] if path]
    Gimp.context_push()
    try:
        Gimp.context_set_defaults()
        items = dl.arrange(design.get('layout'), width, height, design.get('words') or {}, len(files), palette,
                           dl.find(dl.LETTERINGS, design.get('lettering')), measure)
        builder = _Builder(width, height, files)
        for item in items:
            getattr(builder, item['type'])(item)
        image = builder.image
        image.set_resolution(resolution, resolution)
        for layer in image.get_layers():
            if layer.is_text_layer():
                image.set_selected_layers([layer])
                break
        image.undo_enable()
        image.clean_all()
    finally:
        Gimp.context_pop()
    return image


def preview(design, size):
    """A GdkPixbuf of the design, its longer side is size"""
    _id, _name, width, height, _resolution = dl.find(dl.FORMATS, design.get('format'))
    image = build(design, size / max(width, height))
    try:
        return image.get_thumbnail(image.get_width(), image.get_height(), Gimp.PixbufTransparency.KEEP_ALPHA)
    finally:
        image.delete()
