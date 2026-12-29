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

exports: measure, build, preview, readable_file, colors_of, add_background, svg_pixbuf, background_name, in_language,
         extent, load_picture, keep_original, paint_gradient, faces, framing, write_note, vector,
         Builder,
         BACKGROUND, GRADIENT, TEXT, ORIGINAL, FRAME, DESIGN, BUILT, PLACE, COLOR
used_by: create_ai.py, design_jobs.py, background_window.py, templates.py, easy_edit.py
rules:   the preview and the finished image come from the same code, so what a person chooses is
         what they get. Pictures are frames of the Frame tool: a click on them puts in another one.
         A tint is an effect on the frame, so another picture gets it too. Backgrounds are vector layers;
         only small previews draw them as one picture. Texts stay texts. Only on the main thread, as everything that calls GIMP.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import base64
import hashlib
import json
import os

import gi
gi.require_version('Gimp', '3.0')
gi.require_version('Babl', '0.1')
gi.require_version('Gegl', '0.4')
gi.require_version('GdkPixbuf', '2.0')
from gi.repository import Babl, GdkPixbuf, Gegl, Gimp, Gio, GLib

import background_art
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


def extent(text, name):
    """(width, height, ascent) at a font size of 1"""
    key = (text, name)
    if key not in _extents:
        _ok, width, height, ascent, _descent = Gimp.text_get_extents_font(text, 500, _font(name))
        _extents[key] = (width / 500, height / 500, ascent / 500)
    return _extents[key]


def measure(text, name):
    return extent(text, name)[0] if text.strip() else 0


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


def _cache():
    return os.path.join(GLib.get_user_cache_dir(), 'GIMPCraft', 'pictures')


def load_picture(path):
    """Upright and in the colors of the page: photographers often use Adobe RGB, which looks dull without this"""
    whole = GdkPixbuf.Pixbuf.new_from_file(readable_file(path, _cache()))
    profile = whole.get_option('icc-profile')
    whole = whole.apply_embedded_orientation() or whole
    if not profile:
        return whole
    try:
        return _in_srgb(whole, Gimp.ColorProfile.new_from_icc_profile(base64.b64decode(profile)))
    except (GLib.Error, TypeError, ValueError):     # a broken profile, then it is shown as it is
        return whole


def _in_srgb(picture, profile):
    srgb = Gimp.ColorProfile.new_rgb_srgb()
    if not profile or not profile.is_rgb() or profile.is_equal(srgb):
        return picture
    width, height, channels = picture.get_width(), picture.get_height(), picture.get_n_channels()
    form, stride, row = "R'G'B'A u8" if channels == 4 else "R'G'B' u8", picture.get_rowstride(), width * channels
    transform = Gimp.ColorTransform.new(profile, Babl.format(form), srgb, Babl.format(form),
                                        Gimp.ColorRenderingIntent.RELATIVE_COLORIMETRIC,
                                        Gimp.ColorTransformFlags.BLACK_POINT_COMPENSATION)
    if not transform:                               # there is nothing to change
        return picture
    data, area = picture.read_pixel_bytes().get_data(), Gegl.Rectangle.new(0, 0, width, height)
    before, after = (Gegl.Buffer.new(form, 0, 0, width, height) for _ in range(2))
    before.set(area, form, b''.join(data[top:top + row] for top in range(0, height * stride, stride)))
    transform.process_buffer(before, area, after, area)
    return GdkPixbuf.Pixbuf.new_from_bytes(GLib.Bytes.new(after.get(area, 1.0, form, Gegl.AbyssPolicy.NONE)),
                                           GdkPixbuf.Colorspace.RGB, channels == 4, 8, width, height, row)


def _cover(path, width, height):
    """The picture, just large enough to cover width x height"""
    key = (path, width, height)
    if key not in _pixbufs:
        whole = load_picture(path)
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

BACKGROUND = 'gimpcraft-background'
GRADIENT = 'gimpcraft-gradient'     # its colors, to paint it again
TEXT = 'gimpcraft-text'             # what easy_edit.py needs to know about a text
ORIGINAL = 'gimpcraft-original'     # the file of a picture, so that it stays sharp when it gets larger
MOST_ORIGINAL = 12 * 1024 * 1024
# How design_again.py arranges the page again when there is one more person
DESIGN = 'gimpcraft-design'         # on the image: layout, colors, letters and words
BUILT = 'gimpcraft-built'           # on the layers that belong to it, people add others
PLACE = 'gimpcraft-place'           # on a frame: {'number', 'person', 'tint'}
COLOR = 'gimpcraft-color'           # on a shape: the color that the template gave it
KEEP = Gimp.PARASITE_PERSISTENT | Gimp.PARASITE_UNDOABLE


def write_note(item, name, value):
    item.attach_parasite(Gimp.Parasite.new(name, KEEP, json.dumps(value).encode()))


# ---- Faces --------------------------------------------------------------------

def faces(layer):
    """[(x, y, width, height)] in parts of the layer. The core finds them; without that there are none."""
    procedure = Gimp.get_pdb().lookup_procedure('gimp-drawable-find-faces')
    if not procedure:
        return []
    config = procedure.create_config()
    config.set_property('drawable', layer)
    result = procedure.run(config)
    if result.index(0) != Gimp.PDBStatusType.SUCCESS:
        return []
    numbers, wide, tall = [int(number) for number in (result.index(1) or '').split()], layer.get_width(), layer.get_height()
    return [(numbers[i] / wide, numbers[i + 1] / tall, numbers[i + 2] / wide, numbers[i + 3] / tall)
            for i in range(0, len(numbers) - 3, 4)]


def framing(found, wide, tall, w, h, portrait, most=2.6):
    """(zoom, across, down) as in easy_edit.Picture.place(), so that the faces are where one looks.

    found: from faces(), wide and tall: the picture when it just covers the frame, w and h: the frame
    portrait: it is about one person, whose head should be as large as those next to it
    """
    if not found:
        return 1.0, 0.5, 0.4
    found = sorted(found, key=lambda box: -box[2] * box[3])
    main = [box for box in found if box[2] * box[3] > 0.25 * found[0][2] * found[0][3]]
    if portrait:
        main = main[:1]
    left, top = min(box[0] for box in main), min(box[1] for box in main)
    right, foot = max(box[0] + box[2] for box in main), max(box[1] + box[3] for box in main)
    zoom = min(most, max(1.0, 0.42 * min(h, 1.2 * w) / ((foot - top) * tall))) if portrait else 1.0
    return zoom, (left + right) / 2, (top + foot) / 2 + (0.02 if portrait else 0.08) * h / (tall * zoom)


def svg_pixbuf(marks, width, height, scale=1.0):
    loader = GdkPixbuf.PixbufLoader.new_with_type('svg')
    loader.write(background_art.to_svg(marks, width, height, scale).encode())
    loader.close()
    return loader.get_pixbuf()


def background_name(data):
    """In the language of the program, or in English"""
    return in_language(data['name'])


def in_language(names):
    for language in GLib.get_language_names():
        if language[:2] in names:
            return names[language[:2]]
    return names['en']


def add_background(image, data, settings, parent, position):
    """The layers of a background, in a group that remembers how it was made. Shapes are vector layers: they
    stay sharp at every size."""
    width, height = image.get_width(), image.get_height()
    settings = background_art.settings_of(data, settings)
    whole = Gimp.GroupLayer.new(image, background_name(data))
    image.insert_layer(whole, parent, position)
    # Marks of one layer in the file go into one group, and those of one thing into a group of their own
    groups, order = {}, []
    for mark in background_art.arrange(data, width, height, settings):
        if mark['group'] not in groups:
            groups[mark['group']] = []
            order.append(mark['group'])
        groups[mark['group']].append(mark)
    for key in order:
        marks, name = groups[key], in_language(groups[key][0]['name'])
        if marks[0]['kind'] == 'gradient':
            _gradient(image, whole, name, marks[0]['colors'], width, height)
            continue
        pieces = [(mark, path) for mark in marks for path in background_art.apart(mark)]
        within = whole
        if len(pieces) > 1:
            within = Gimp.GroupLayer.new(image, name)
            image.insert_layer(within, whole, 0)
            within.set_expanded(False)
        things = {}
        for mark, _path in pieces:
            things[mark['part']] = things.get(mark['part'], 0) + 1
        inner = {}
        for mark, path in pieces:
            target = within
            if len(things) > 1 and things[mark['part']] > 1:
                target = inner.get(mark['part'])
                if target is None:
                    target = inner[mark['part']] = Gimp.GroupLayer.new(image, name)
                    image.insert_layer(target, within, 0)
                    target.set_expanded(False)
            vector(image, target, name, mark, path)
    whole.set_expanded(False)
    whole.attach_parasite(Gimp.Parasite.new(BACKGROUND, Gimp.PARASITE_PERSISTENT | Gimp.PARASITE_UNDOABLE,
                                            json.dumps({'data': data, 'settings': settings}).encode()))
    return whole


def keep_original(layer, path):
    """Like a smart object: the picture itself goes along, not the place where it was on this computer"""
    path = readable_file(path, _cache())
    if os.path.getsize(path) <= MOST_ORIGINAL:
        with open(path, 'rb') as file:
            layer.attach_parasite(Gimp.Parasite.new(ORIGINAL, Gimp.PARASITE_PERSISTENT | Gimp.PARASITE_UNDOABLE,
                                                    base64.b64encode(file.read())))     # the binding takes no byte above 127


def _gradient(image, parent, name, colors, width, height):
    layer = Gimp.Layer.new(image, name, width, height, Gimp.ImageType.RGBA_IMAGE, 100, Gimp.LayerMode.NORMAL)
    image.insert_layer(layer, parent, 0)
    paint_gradient(layer, colors)


def paint_gradient(layer, colors):
    """Even steps from the top to the bottom"""
    image, width, height = layer.get_image(), layer.get_width(), layer.get_height()
    selected = None if Gimp.Selection.is_empty(image) else Gimp.Selection.save(image)
    Gimp.context_push()
    try:
        Gimp.context_set_defaults()
        Gimp.Selection.none(image)
        Gimp.context_set_foreground(Gegl.Color.new(colors[0]))
        layer.edit_fill(Gimp.FillType.FOREGROUND)
        Gimp.context_set_gradient_fg_bg_rgb()
        Gimp.context_set_gradient_reverse(False)
        Gimp.context_set_opacity(100)
        for i in range(len(colors) - 1):
            top, foot = round(height * i / (len(colors) - 1)), round(height * (i + 1) / (len(colors) - 1))
            if foot <= top:
                continue
            Gimp.context_set_foreground(Gegl.Color.new(colors[i]))
            Gimp.context_set_background(Gegl.Color.new(colors[i + 1]))
            x, y = layer.get_offsets()[1:]
            image.select_rectangle(Gimp.ChannelOps.REPLACE, x, y + top, width, height - top)
            layer.edit_gradient_fill(Gimp.GradientType.LINEAR, 0, False, 1, 0, True, 0, top, 0, foot)
        Gimp.Selection.none(image)
    finally:
        Gimp.context_pop()
    if selected:
        image.select_item(Gimp.ChannelOps.REPLACE, selected)
        image.remove_channel(selected)
    layer.attach_parasite(Gimp.Parasite.new(GRADIENT, Gimp.PARASITE_PERSISTENT | Gimp.PARASITE_UNDOABLE,
                                            json.dumps(colors).encode()))


def vector(image, parent, name, mark, path):
    svg = ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d"><path d="%s"/></svg>'
           % ((image.get_width(), image.get_height()) * 2 + (background_art.path_data(path),)))
    _found, paths = image.import_paths_from_string(svg, -1, True, False)
    paths[0].set_name(name)
    layer = Gimp.VectorLayer.new(image, paths[0])
    layer.set_name(name)
    line, color = mark['width'] > 0, Gegl.Color.new(mark['color'])
    layer.set_enable_fill(not line)
    layer.set_enable_stroke(line)
    if line:
        layer.set_stroke_width(mark['width'])
        layer.set_stroke_width_unit(Gimp.Unit.pixel())
        layer.set_stroke_cap_style(Gimp.CapStyle.ROUND)
        layer.set_stroke_join_style(Gimp.JoinStyle.ROUND)
        layer.set_stroke_color(color)
    elif 'first' in mark:
        write_note(layer, COLOR, {'first': mark['first'], 'name': mark['name']})
        layer.set_fill_color(color)
    else:
        layer.set_fill_color(color)
    layer.set_opacity(mark['opacity'])
    image.insert_layer(layer, parent, 0)
    layer.refresh()
    return layer


class Builder:
    """image: one that is open already, which gets the layers above its own ones"""

    def __init__(self, width, height, files, quick=False, image=None):
        self.files, self.quick, self.frame, self.parent = files, quick, None, None
        self.image = image or Gimp.Image.new(width, height, Gimp.ImageBaseType.RGB)
        if not image:
            self.image.undo_disable()

    def draw(self, items):
        before = {layer.get_id() for layer in self.image.get_layers()}
        for number, item in enumerate(items):
            self.gather(items, number)
            getattr(self, item['type'])(item)
        if not self.quick:
            for layer in self.image.get_layers():
                if layer.get_id() not in before:
                    layer.attach_parasite(Gimp.Parasite.new(BUILT, KEEP, b'1'))

    def gather(self, items, number):
        """Three or more shapes of the same kind in a row, like the grooves of a record, get into a group"""
        def alike(one, two):
            return (one['name'] == two['name'] and all(item['type'] in ('rect', 'ellipse', 'polygon') and 'shade' not in item
                                                      for item in (one, two)))
        if self.quick or (number and self.parent and alike(items[number - 1], items[number])):
            return
        self.parent = None
        if number + 2 < len(items) and alike(items[number], items[number + 1]) and alike(items[number], items[number + 2]):
            self.parent = Gimp.GroupLayer.new(self.image, _(items[number]['name']))
            self.image.insert_layer(self.parent, None, 0)
            self.parent.set_expanded(False)

    # The "legacy" modes mix colors as design_layouts.py does. In linear light, which the others use, a
    # black shade would hardly be seen and light words on it could not be read.
    NORMAL = Gimp.LayerMode.NORMAL_LEGACY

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

    def _shape(self, item, path):
        """A vector layer. Small previews get pixels, which are drawn faster."""
        mark = {'color': item['color'], 'first': item.get('first', item['color']), 'name': item['name'], 'width': 0, 'opacity': item.get('opacity', 100), 'holes': False, 'path': path}
        pieces, parent = background_art.apart(mark), self.parent
        if len(pieces) > 1:                         # where they overlap, one path would have a hole
            parent = Gimp.GroupLayer.new(self.image, _(item['name']))
            self.image.insert_layer(parent, self.parent, 0)
            parent.set_expanded(False)
            parent.set_opacity(mark['opacity'])     # as one thing, or it would be darker where they overlap
            mark['opacity'] = 100
        for piece in pieces:
            layer = vector(self.image, parent, _(item['name']), mark, piece)
            if 'opacity' in item:
                layer.set_mode(self.NORMAL)
        if len(pieces) > 1 and 'opacity' in item:
            parent.set_mode(self.NORMAL)

    def space(self, _item):
        """design_again.py puts something there"""

    def rect(self, item):
        box = self._box(item)
        if not self.quick and 'shade' not in item:
            x, y, w, h = box
            self._shape(item, [('M', x, y), ('L', x + w, y), ('L', x + w, y + h), ('L', x, y + h), ('Z',)])
            return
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
        if not self.quick:
            a, b = item['width'] / 2, item['height'] / 2
            self._shape(item, background_art.oval(item['x'] + a, item['y'] + b, a, b))
            return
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
        if not self.quick:
            self._shape(item, [step for line in item['outlines'] for step in background_art.shape(*line)])
            return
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
            wide, tall = pixbuf.get_width(), pixbuf.get_height()
            across, down = (wide - w) / 2, (tall - h) * FOCUS
            found = [] if self.quick else faces(layer)
            if found:
                _zoom, a, b = framing(found, wide, tall, w, h, False)
                across, down = min(wide - w, max(0, a * wide - w / 2)), min(tall - h, max(0, b * tall - h / 2))
            layer.set_offsets(x - round(across), y - round(down))
            if not self.quick:
                keep_original(layer, path)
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
            for line in item.get('holes', ()):
                self.image.select_polygon(Gimp.ChannelOps.SUBTRACT, [value for point in line for value in point])
        elif item['shape'] == 'windows':
            Gimp.Selection.none(self.image)
            for left, top, width, height in item['windows']:
                self.image.select_rectangle(add, round(left), round(top), max(1, round(width)), max(1, round(height)))
        else:
            self.image.select_rectangle(replace, x, y, w, h)
        mask.edit_fill(Gimp.FillType.WHITE)
        group.set_edit_mask(False)
        Gimp.Selection.none(self.image)
        self.frame = group
        group.attach_parasite(Gimp.Parasite.new(
            FRAME, Gimp.PARASITE_PERSISTENT | Gimp.PARASITE_UNDOABLE, b'1'))
        self.place = {'number': item['number'], 'person': item.get('person')}
        if not self.quick:
            write_note(group, PLACE, self.place)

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
        """An effect on the frame, not a layer over it: the picture stays the one that a click finds, and another
        picture in the frame gets the same colors"""
        if self.frame is None:
            return
        tint = Gimp.DrawableFilter.new(self.frame, 'gimp:gradient-map', _(item['name']))
        config = tint.get_config()
        for name, color in (('shadows', item['dark']), ('midtones', dl.mix(item['dark'], item['light'], 0.5)),
                            ('highlights', item['light'])):
            config.set_property(name, Gegl.Color.new(color))
        config.set_property('keep-light', False)
        tint.update()
        self.frame.append_filter(tint)
        if not self.quick:
            write_note(self.frame, PLACE, dict(self.place, tint=[item.get('first_dark', item['dark']), item.get('first_light', item['light'])]))

    def background(self, item):
        data, settings = item['data'], item['settings']
        width, height = self.image.get_width(), self.image.get_height()
        marks = background_art.arrange(data, width, height, settings)
        if self.quick:
            layer = Gimp.Layer.new_from_pixbuf(self.image, _(item['name']), svg_pixbuf(marks, width, height), 100,
                                               Gimp.LayerMode.NORMAL, 0, 0)
            self.image.insert_layer(layer, None, 0)
            return
        add_background(self.image, data, settings, None, 0)

    def text(self, item):
        if not item['text'].strip():
            return
        size = item['size']
        _width, height, ascent = extent('Hg', item['font'])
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
        if not self.quick:                          # easy_edit.py lays it out again when the words change
            note = {'name': item['name'], 'lines': len(item['text'].splitlines()), 'limit': item['limit'],
                    'spacing': item['spacing'], 'size': size, 'align': item['align'], 'page': self.image.get_width(), 'written': '' if item['hidden'] else item['written'],
                    'color': item.get('first', item['color']), 'font': item.get('first_font', item['font'])}
            note.update({name: item[name] for name in ('person', 'room') if item[name] is not None})
            write_note(layer, TEXT, note)
        if item['hidden']:
            layer.set_visible(False)


def build(design, scale=1.0, quick=False):
    """The image of a design:

    {'format', 'layout', 'palette' (an id or an entry), 'lettering', 'words': {...}, 'files': [path],
     'frames': how many places for pictures there are at least}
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
        pictures = max(len(files), design.get('frames', 0))
        lettering = dl.find(dl.LETTERINGS, design.get('lettering'))
        items = dl.arrange(design.get('layout'), width, height, design.get('words') or {}, pictures, palette, lettering, measure)
        builder = Builder(width, height, files, quick)
        builder.draw(items)
        image = builder.image
        if not quick:
            write_note(image, DESIGN, {'layout': dl.find(dl.LAYOUTS, design.get('layout'))[0], 'palette': list(palette),
                                       'lettering': lettering[0], 'pictures': pictures, 'words': design.get('words') or {},
                                       'drawn': sorted({item['name'] for item in items if item['type'] == 'text'})})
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
    image = build(design, size / max(width, height), quick=True)
    try:
        return image.get_thumbnail(image.get_width(), image.get_height(), Gimp.PixbufTransparency.KEEP_ALPHA)
    finally:
        image.delete()
