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

"""Easy edit: the words, pictures and colors of an open design, without having to know what a layer is.

exports: written, put_several, PROC_NAME, HUE_PROC_NAME, create_procedure, Window, run_after, texts, frames, Picture, Colors, set_text
used_by: local-ai.py, create_ai.py, templates.py, test-easy-edit.py
rules:   it changes the layers that are there, so what a professional did to them in the meantime stays. Only
         design_again.py builds the design again, when somebody adds or removes a part of it. Every change is one step for Undo. No step may lose words.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import base64
import json
import os
import re

import gi
gi.require_version('Gimp', '3.0')
gi.require_version('Gegl', '0.4')
gi.require_version('GdkPixbuf', '2.0')
from gi.repository import Babl, GdkPixbuf, Gegl, Gimp, GLib, GObject

import design_again
import design_builder
import design_extras
import design_page
import picture_window
from design_page import strongest, turned
import window_parts

def N_(message): return message
def _(message): return GLib.dgettext(None, message)

PROC_NAME = 'python-fu-easy-edit'
HUE_PROC_NAME = 'python-fu-hue'
KEEP = Gimp.PARASITE_PERSISTENT | Gimp.PARASITE_UNDOABLE
HUE = 'gegl:hue-chroma'
TINT = 'gimp:gradient-map'
PAD = 176               # the picture that can be moved


def _all(layers):
    for layer in layers:
        yield layer
        if layer.is_group():
            yield from _all(layer.get_children())


def _note(item, name):
    """What the builder wrote on a layer, or None"""
    parasite = item.get_parasite(name)
    try:
        return json.loads(bytes(parasite.get_data()).decode()) if parasite else None
    except (ValueError, UnicodeDecodeError):
        return None


class _Step:
    """One step for Undo"""

    def __init__(self, image):
        self.image = image

    def __enter__(self):
        self.image.undo_group_start()

    def __exit__(self, *_error):
        self.image.undo_group_end()
        try:
            Gimp.displays_flush()
        except (GLib.Error, TypeError):
            pass                                    # gimp-console has no displays


# ---- Words ------------------------------------------------------------------

def texts(image):
    """The text layers, as one reads them: from the top"""
    found = [layer for layer in _all(image.get_layers()) if layer.is_text_layer()]
    return sorted(found, key=lambda layer: layer.get_offsets()[2])


def text_of(layer):
    text = layer.get_text()
    if text is None:                                # some letters have a look of their own
        markup = layer.get_markup() or ''
        text = ''.join(part.split('>', 1)[-1] for part in markup.split('<')) if '<' in markup else markup
        for sign, letter in (('&lt;', '<'), ('&gt;', '>'), ('&quot;', '"'), ('&apos;', "'"), ('&#39;', "'"), ('&amp;', '&')):
            text = text.replace(sign, letter)
    return text


def written(layer):
    """What somebody wrote. Where the lines end in the picture is up to the design."""
    text = text_of(layer) or ''
    note = _note(layer, design_builder.TEXT)
    if not note:
        return text
    if not layer.get_visible():
        return ''
    if ' '.join((note.get('written') or '').split()) == ' '.join(text.split()):
        return note['written']
    return text if note.get('name') in ('Details', 'Programme') else ' '.join(text.split())


class _Measure:
    measure = staticmethod(design_builder.measure)


def _metrics(layer):
    """(font, size, top of the capitals, bottom, left, right) of a text"""
    font, size = layer.get_font().get_name(), layer.get_font_size()[0]
    _ok, x, y = layer.get_offsets()
    ascent = design_builder.extent('Hg', font)[2]
    top = y + (ascent - design_page.CAPITALS.get(font, 0.70)) * size
    return font, size, top, y + layer.get_height(), x, x + layer.get_width()


def set_text(layer, text):
    """Other words, in the place of the old ones: smaller when they are longer, but never cut off"""
    image, note = layer.get_image(), _note(layer, design_builder.TEXT)
    with _Step(image):
        if note:
            note['written'] = text
        if not text.strip():
            layer.set_visible(False)                # an empty text layer would have no place
            if note:
                design_builder.write_note(layer, design_builder.TEXT, note)
            return
        layer.set_visible(True)
        if not note:                                # not from a template
            layer.set_text(text)
            return
        scale = image.get_width() / note['page']    # somebody may have scaled the image
        font, size, top, _bottom, left, right = _metrics(layer)
        if abs(size - note.get('now', note['size']) * scale) > 0.02 * size:
            note['size'] = size / scale             # or the text
        limit = max(note['limit'] * scale, 1)
        unit = min(image.get_width(), image.get_height()) / 100
        # Down to the next text below it
        start = {'left': left, 'center': (left + right) / 2, 'right': right}[note['align']]
        start -= {'left': 0, 'center': limit / 2, 'right': limit}[note['align']]
        below = [other for other in map(_metrics, (other for other in texts(image)
                                                   if other.get_id() != layer.get_id() and other.get_visible()))
                 if other[2] > top + size * 0.5 and other[4] < start + limit and other[5] > start]
        foot = min([other[2] - 1.2 * unit - 0.27 * size for other in below], default=image.get_height() - 3 * unit)
        old = design_page.CAPITALS.get(font, 0.70) * size
        if 'room' in note:                          # a card or a picture can be next, too
            foot = min(foot, top + note['room'] * scale - 0.27 * size)
        most = max(foot - top, old)
        # Much smaller before it runs over what is below, wants_room() offers to arrange the page again then
        for least in (0.3 if 'room' in note else 0.55, 0.3, 0.15):
            made = design_page.Text(_Measure, text, font, note['size'] * scale, limit, most, note['spacing'], least, note['name'])
            if ' '.join(' '.join(made.lines).split()) == ' '.join(text.split()):
                break
        else:                                       # never cut off
            made = design_page.Text(_Measure, text, font, note['size'] * scale * 0.3, limit, 1e9, note['spacing'], 0.55, note['name'])
        _place(layer, '\n'.join(made.lines), font, made.size, made.spacing, note['align'],
               {'left': left, 'center': (left + right) / 2, 'right': right}[note['align']], top)
        note['now'] = made.size / scale
        layer.attach_parasite(Gimp.Parasite.new(design_builder.TEXT, KEEP, json.dumps(note).encode()))


def wants_room(layer):
    """Whether its words had to become small to fit, or left a gap: then the page is better arranged again"""
    note = _note(layer, design_builder.TEXT) or {}
    if 'size' not in note:
        return None
    if not layer.get_visible():
        return 'gap' if note.get('written') == '' else None
    lines, most = len(text_of(layer).splitlines()), note.get('lines', 0)
    if note.get('now', note['size']) < 0.88 * note['size'] or (
            note['name'] == 'Programme' and lines > max(most, len(note.get('written', '').splitlines()))):
        return 'small'
    return 'gap' if lines < most else None


def _place(layer, text, font, size, spacing, align, x, top):
    height, ascent = design_builder.extent('Hg', font)[1:]
    layer.set_font_size(size, Gimp.Unit.pixel())
    layer.set_text(text)
    layer.set_line_spacing(spacing * size - height * size if '\n' in text else 0)
    shift = {'left': 0, 'center': 0.5, 'right': 1}[align] * layer.get_width()
    layer.set_offsets(round(x - shift), round(top - (ascent - design_page.CAPITALS.get(font, 0.70)) * size))


def grow_text(layer, factor):
    """Larger or smaller, from where it begins"""
    note = _note(layer, design_builder.TEXT) or {}
    align = note.get('align', 'left')
    with _Step(layer.get_image()):
        font, size, top, _bottom, left, right = _metrics(layer)
        x = {'left': left, 'center': (left + right) / 2, 'right': right}[align]
        spacing = note.get('spacing') or design_builder.extent('Hg', font)[1] + layer.get_line_spacing() / size
        _place(layer, text_of(layer), font, size * factor, spacing, align, x, top)


# ---- Pictures ---------------------------------------------------------------

def frames(image):
    """The frames of the Frame tool, as one reads them: line by line, from the left"""
    found = [layer for layer in _all(image.get_layers()) if layer.is_group() and layer.get_parasite(design_builder.FRAME)]
    boxes = {layer.get_id(): Picture(layer).box for layer in found}
    order = []
    for layer in sorted(found, key=lambda layer: boxes[layer.get_id()][1]):
        _x, y, _w, h = boxes[layer.get_id()]
        # In the same line if its middle is beside the first one of that line
        if order and y + h / 2 < boxes[order[-1][0].get_id()][1] + boxes[order[-1][0].get_id()][3]:
            order[-1].append(layer)
        else:
            order.append([layer])
    return [layer for line in order for layer in sorted(line, key=lambda layer: boxes[layer.get_id()][0])]


class Picture:
    """What is in a frame. It always covers all of the frame."""

    def __init__(self, frame):
        self.frame, self.image = frame, frame.get_image()
        self.box = self._find_box()
        self.source = self.kept = None

    def _find_box(self):
        """What is seen of the frame: the white part of its mask"""
        _ok, x, y = self.frame.get_offsets()
        width, height, mask = self.frame.get_width(), self.frame.get_height(), self.frame.get_mask()
        if mask is None:
            return x, y, width, height
        scale = min(1, 1000 / max(width, height))
        small = mask.get_thumbnail(max(1, round(width * scale)), max(1, round(height * scale)), Gimp.PixbufTransparency.KEEP_ALPHA)
        data, line, step = small.get_pixels(), small.get_rowstride(), small.get_n_channels()
        rows = [max(data[j * line:j * line + small.get_width() * step:step]) > 8 for j in range(small.get_height())]
        if not any(rows):
            return x, y, width, height
        top, foot = rows.index(True), len(rows) - rows[::-1].index(True)
        columns = [any(data[j * line + i * step] > 8 for j in range(top, foot)) for i in range(small.get_width())]
        left, right = columns.index(True), len(columns) - columns[::-1].index(True)
        a, b = width / small.get_width(), height / small.get_height()
        left, top = max(0, int(left * a) - 1), max(0, int(top * b) - 1)
        return x + left, y + top, min(width, int(right * a) + 2) - left, min(height, int(foot * b) + 2) - top

    @property
    def layer(self):
        """None if it is empty. The second empty one is called "Empty Frame #1", and the templates were made in English"""
        return next((layer for layer in self.frame.get_children()
                     if not layer.get_name().startswith((_("Empty Frame"), "Empty Frame"))), None)

    def place(self):
        """(how much larger than needed, the point in the middle of the frame as parts of the picture)"""
        layer, (x, y, w, h) = self.layer, self.box
        _ok, a, b = layer.get_offsets()
        width, height = layer.get_width(), layer.get_height()
        return (min(width / w, height / h), (x + w / 2 - a) / width, (y + h / 2 - b) / height)

    def _spot(self, width, height, across, down):
        x, y, w, h = self.box
        return (round(min(x, max(x + w - width, x + w / 2 - across * width))),
                round(min(y, max(y + h - height, y + h / 2 - down * height))))

    def move(self, across, down):
        layer = self.layer
        with _Step(self.image):
            layer.set_offsets(*self._spot(layer.get_width(), layer.get_height(), across, down))

    def put(self, path, name=None):
        """Another picture. If there are faces in it they are in the middle, and those of portraits are equally large"""
        self._keep_nothing()
        self.source = design_builder.load_picture(path)
        with _Step(self.image):
            self._fill(1.0, 0.5, 0.4, path, name)
            found = design_builder.faces(self.layer)
            if found:
                _x, _y, w, h = self.box
                width, height = self.layer.get_width(), self.layer.get_height()
                person = (_note(self.frame, design_builder.PLACE) or {}).get('person') is not None
                portrait = person or w * h < self.image.get_width() * self.image.get_height() / 6
                sharp = max(1.0, 1.8 * self.source.get_width() / width)     # not larger than the photo allows
                zoom, across, down = design_builder.framing(found, width, height, w, h, portrait, min(2.6, sharp))
                if zoom > 1.02:
                    self._fill(zoom, across, down, path, name)
                else:
                    self.move(across, down)

    def adopt(self, layer, zoom, across, down):
        """The picture of another frame, as it was in there"""
        # The empty one stays until _fill() is ready: without it the mask would be cut to where the picture was before
        self.image.insert_layer(layer, self.frame, 0)
        self._load(layer)
        self._fill(zoom, across, down)

    def zoom(self, zoom):
        """1 just covers the frame"""
        layer = self.layer
        _old, across, down = self.place()
        self._load(layer)
        self._fill(max(1.0, zoom), across, down)

    def _load(self, layer):
        """The file of the picture, or its pixels if the file is not known"""
        if self.source is None and self.kept is None:
            original = layer.get_parasite(design_builder.ORIGINAL)
            if original:
                try:
                    loader = GdkPixbuf.PixbufLoader()
                    loader.write(base64.b64decode(bytes(original.get_data())))
                    loader.close()
                    self.source = loader.get_pixbuf()
                    self.source = self.source.apply_embedded_orientation() or self.source
                except GLib.Error:
                    self.source = None
            if self.source and abs(self.source.get_width() / self.source.get_height() * layer.get_height() / layer.get_width() - 1) > 0.02:
                self.source = None                  # somebody has changed the layer since then
            if self.source is None:                 # its pixels as they are now, not those of the last step
                self.kept = Gimp.Image.new(layer.get_width(), layer.get_height(), self.image.get_base_type())
                self.kept.undo_disable()
                self.kept.insert_layer(Gimp.Layer.new_from_drawable(layer, self.kept), None, 0)

    def _fill(self, zoom, across, down, path=None, name=None):
        _x, _y, w, h = self.box
        old, layer = self.frame.get_children(), self.layer
        source = self.source or self.kept.get_layers()[0]
        scale = max(w / source.get_width(), h / source.get_height()) * zoom
        width, height = max(w, round(source.get_width() * scale)), max(h, round(source.get_height() * scale))
        # Named after its file, like a picture that is dragged into the program
        name = name or os.path.splitext(os.path.basename(path))[0] if path else layer.get_name() if layer else _("Picture")
        with _Step(self.image):
            if self.source:
                pixbuf = self.source.scale_simple(width, height, GdkPixbuf.InterpType.HYPER if scale < 1 else
                                                  GdkPixbuf.InterpType.BILINEAR)
                new = Gimp.Layer.new_from_pixbuf(self.image, _("Picture"), pixbuf, 100, Gimp.LayerMode.NORMAL, 0, 0)
            else:
                new = Gimp.Layer.new_from_drawable(source, self.image)
            # First the new one, then the old one goes. The mask would be cut if the frame was empty.
            self.image.insert_layer(new, self.frame, 0)
            if not self.source:
                new.scale(width, height, False)
            new.set_offsets(*self._spot(width, height, across, down))
            if path:
                design_builder.keep_original(new, path)
            elif layer and layer.get_parasite(design_builder.ORIGINAL):
                new.attach_parasite(layer.get_parasite(design_builder.ORIGINAL))
            for item in old:
                self.image.remove_layer(item)
            new.set_name(name)                      # it was taken until now

    def _keep_nothing(self):
        if self.kept and self.kept.is_valid():
            self.kept.delete()
        self.source = self.kept = None

    close = _keep_nothing


def put_several(image, paths):
    """The empty places first, then the others from the beginning"""
    places = [Picture(frame) for frame in frames(image)]
    places.sort(key=lambda picture: picture.layer is not None)
    broken = []
    with _Step(image):
        for picture, path in zip(places, paths):
            try:
                picture.put(path)
            except (GLib.Error, OSError):           # the others can still be used
                broken.append(os.path.basename(path))
            finally:
                picture.close()
    if broken:
        raise RuntimeError(_("“%s” cannot be opened as a picture.") % ', '.join(broken))
    if len(paths) > len(places):
        raise RuntimeError(_("There are only %d places. Add a place first, then the other pictures.") % len(places))


# ---- Colors -----------------------------------------------------------------

def _hex(color):
    data = bytes(color.get_bytes(Babl.format("R'G'B' u8")).get_data())
    return '#%02x%02x%02x' % tuple(data[:3])


# The program keeps no undo for a shape or an effect that a plug-in changes. So a changed copy takes its place,
# because putting in and taking away can be undone.

def _new_effect(layer, old, operation, name, settings):
    new = Gimp.DrawableFilter.new(layer, operation, name)
    if old:
        new.set_opacity(old.get_opacity())
        new.set_blend_mode(old.get_blend_mode())
        new.set_visible(old.get_visible())
    for key, value in settings.items():
        new.get_config().set_property(key, value)
    new.update()
    layer.append_filter(new)
    if old:
        old.delete()
    return new


class _Text:
    def __init__(self, layer):
        self.layer = layer

    def change(self, colors):
        self.layer.set_color(Gegl.Color.new(colors['text']))


class _Shape:
    def __init__(self, image, layer):
        self.image, self.layer = image, layer

    def change(self, colors):
        old, name = self.layer, self.layer.get_name()
        selected = self.image.get_selected_layers()
        new = old.copy()
        if 'fill' in colors:
            new.set_fill_color(Gegl.Color.new(colors['fill']))
        if 'stroke' in colors:
            new.set_stroke_color(Gegl.Color.new(colors['stroke']))
        self.image.insert_layer(new, old.get_parent(), self.image.get_item_position(old))
        new.refresh()                               # without it the old color stays on the page
        self.image.remove_layer(old)
        new.set_name(name)                          # it was taken until now
        self.image.set_selected_layers([new if layer.get_id() == old.get_id() else layer for layer in selected])
        self.layer = new


class _Tint:
    NAMES = ('shadows', 'midtones', 'highlights')

    def __init__(self, frame, effect):
        self.frame, self.effect = frame, effect

    def change(self, colors):
        config = self.effect.get_config()
        settings = {name: Gegl.Color.new(colors[name]) if name in colors else config.get_property(name) for name in self.NAMES}
        self.effect = _new_effect(self.frame, self.effect, TINT, self.effect.get_name(), settings)


class _Gradient:
    def __init__(self, layer):
        self.layer = layer

    def change(self, colors):
        now = _note(self.layer, design_builder.GRADIENT)
        design_builder.paint_gradient(self.layer, [colors.get(number, color) for number, color in enumerate(now)])


class Colors:
    """Every color of a design, and where it is"""

    def __init__(self, image):
        self.image, self.places, self.pictures = image, [], []
        inside = set()
        for layer in design_extras.codes(image) + design_extras.logos(image):       # a phone could not read it in other colors
            inside |= {child.get_id() for child in _all([layer])}
        for frame in frames(image):
            inside |= {layer.get_id() for layer in _all(frame.get_children())}
            tint = next((item for item in frame.get_filters() if item.get_operation_name() == TINT), None)
            if tint:
                thing = _Tint(frame, tint)
                for name in _Tint.NAMES:
                    self._add(tint.get_config().get_property(name), name, thing)
            else:
                self.pictures.append(frame)
        for layer in _all(image.get_layers()):
            if layer.is_group() or layer.get_id() in inside:
                continue
            if layer.is_text_layer():
                self._add(layer.get_color(), 'text', _Text(layer))
            elif layer.is_vector_layer():
                shape = _Shape(image, layer)
                if layer.get_enable_fill():
                    self._add(layer.get_fill_color(), 'fill', shape)
                if layer.get_enable_stroke():
                    self._add(layer.get_stroke_color(), 'stroke', shape)
            elif layer.get_parasite(design_builder.GRADIENT):
                gradient = _Gradient(layer)
                for number, color in enumerate(_note(layer, design_builder.GRADIENT) or []):
                    self.places.append([color, color, number, gradient])
            else:
                self.pictures.append(layer)
        self.angle, self.main = 0, strongest(self.used(99))
        self.old_angles = {layer.get_id(): self._angle_of(layer) for layer in self.pictures}

    def _add(self, color, name, thing):
        """places: [color when the window opened, color now, which color of the thing, thing]"""
        if color is not None:
            color = _hex(color)
            self.places.append([color, color, name, thing])

    def used(self, most=12):
        """The colors now, the most used first"""
        count = {}
        for place in self.places:
            count[place[1]] = count.get(place[1], 0) + 1
        return sorted(count, key=lambda color: -count[color])[:most]

    def _change(self, new, pictures=()):
        """pictures: (layer, angle) of those that get another hue. All of it is one step for Undo."""
        things = {}
        for place in self.places:
            color = new(place)
            if color != place[1]:
                things.setdefault(place[3], {})[place[2]] = color
                place[1] = color
        pictures = [(layer, angle) for layer, angle in pictures if abs(self._angle_of(layer) - angle) > 0.01]
        if not things and not pictures:
            return
        with _Step(self.image):
            self.image.freeze_layers()              # twice as fast with many shapes
            try:
                for thing, colors in things.items():
                    thing.change(colors)
            finally:
                self.image.thaw_layers()
            for layer, angle in pictures:
                self._turn_picture(layer, angle)

    def replace(self, old, new):
        """Everything that has one color gets another one"""
        back = turned(new, -self.angle)
        chosen = [place for place in self.places if place[1] == old]
        self._change(lambda place: new if place[1] == old else place[1])
        for place in chosen:
            place[0] = back

    def turn(self, angle, pictures=False):
        """The hue of everything, from what it was when the window opened"""
        self.angle = angle
        self._change(lambda place: turned(place[0], angle),
                     [(layer, ((angle if pictures else 0) + self.old_angles[layer.get_id()] + 180) % 360 - 180)
                      for layer in self.pictures])

    @staticmethod
    def _filter(layer):
        return next((item for item in layer.get_filters() if item.get_operation_name() == HUE), None)

    def _angle_of(self, layer):
        effect = self._filter(layer)
        return effect.get_config().get_property('hue') if effect else 0

    def _turn_picture(self, layer, angle):
        """An effect, the pixels stay as they are"""
        effect = self._filter(layer)
        if angle:
            _new_effect(layer, effect, HUE, _("Hue"), {'hue': angle})
        elif effect:
            effect.delete()


# ---- The window ---------------------------------------------------------------

def _settings_file():
    return os.path.join(Gimp.directory(), 'local-ai', 'easy-edit.json')


def _mode():
    """'easy' or 'legacy', the two ways the program can look"""
    try:
        return 'easy' if Gimp.gimprc_query('easy-layout') == 'yes' else 'legacy'
    except (GLib.Error, TypeError):
        return 'legacy'


def _settings():
    try:
        with open(_settings_file(), encoding='utf-8') as file:
            saved = json.load(file)
            return saved if isinstance(saved, dict) else {}
    except (OSError, ValueError):
        return {}


def wanted():
    """Whether it opens with every template. In the Legacy mode people work with the layers, unless they say so."""
    return bool(_settings().get(_mode(), _mode() == 'easy'))


class Window(window_parts.Parts):
    stays_above = True                              # one looks at the picture while changing it

    def __init__(self, image, only_hue=False):
        super().__init__(HUE_PROC_NAME if only_hue else PROC_NAME)
        Gtk = self.Gtk
        self.image, self.only_hue = image, only_hue
        self.pictures, self.seen, self.waiting = [], None, {}
        self.rows, self.added, self.design = {}, {}, None   # rows: {number of a layer: where it is in this window}
        self.chosen = [layer.get_id() for layer in image.get_selected_layers()]     # so that it begins at the top
        self.window = self._new_window(_("Hue") if only_hue else _("Easy Edit"), PROC_NAME, 380, 150 if only_hue else 880)
        self.window.set_keep_above(self.stays_above)
        self.window.connect('destroy', self._closed)
        page = self._box(spacing=8, margin=12)
        self.window.add(page)
        if not only_hue:
            more = self._label('', 'create-dim')
            more.set_markup(_("Need another picture? %s") % '<a href="pictures">%s</a>' %
                            GLib.markup_escape_text(_("Search free stock photos")))
            more.set_track_visited_links(False)
            more.connect('activate-link', lambda *_args: self._more_pictures() or True)
            page.pack_start(more, False, False, 0)
        self.body = self._box(spacing=8)
        self.body.set_margin_end(14)                # the place of the scrollbar
        if only_hue:
            page.pack_start(self.body, True, True, 0)
        else:
            self.scrolled = self._scrolled(self.body)
            page.pack_start(self.scrolled, True, True, 0)
        self.foot = self.body if only_hue else self._box(spacing=6)     # colors are always in sight
        if not only_hue:
            page.pack_start(self.foot, False, False, 0)
        line = self._box(False, 8)
        if not only_hue:
            always = Gtk.CheckButton(label=_("Open this with every template"), active=wanted())
            always.connect('toggled', self._on_always)
            line.pack_start(always, False, False, 0)
        line.pack_end(self._button(_("_Done"), self.window.destroy, True), False, False, 0)
        if not only_hue:
            undo = self._label(_("Undo works here too: Ctrl+Z in the picture"), 'create-dim')
            page.pack_start(undo, False, False, 0)
        page.pack_start(line, False, False, 0)
        self._fill()
        self.window.connect('focus-in-event', lambda *_args: self._look())
        self.watch = GLib.timeout_add(600, self._watch)
        self.window.show_all()

    def _closed(self, _window):
        GLib.source_remove(self.watch)
        self._finish_typing()
        for picture in self.pictures:
            picture.close()

    def _on_always(self, button):
        saved = dict(_settings(), **{_mode(): button.get_active()})
        os.makedirs(os.path.dirname(_settings_file()), exist_ok=True)
        with open(_settings_file(), 'w', encoding='utf-8') as file:
            json.dump(saved, file)

    def _watch(self):
        if not self.image.is_valid():
            GLib.idle_add(self.window.destroy)
            return True
        # Who clicks a text or a picture on the page sees where it can be changed
        chosen = [layer.get_id() for layer in self.image.get_selected_layers()]
        if chosen != self.chosen:
            self.chosen = chosen
            row = next((self.rows[number] for number in chosen if number in self.rows), None)
            if row:
                self._show_row(row, not self.window.is_active())        # not under the hands of who works here
        return True

    def _settle(self, widget):
        widget.queue_resize()
        if isinstance(widget, self.Gtk.Container):
            for child in widget.get_children():
                self._settle(child)
        return False

    def _show_row(self, row, scroll=True):
        for other in self.rows.values():
            other.get_style_context().remove_class('create-here')
        row.get_style_context().add_class('create-here')
        found = row.translate_coordinates(self.body, 0, 0)
        if found and scroll:
            self.scrolled.get_vadjustment().clamp_page(found[1], found[1] + row.get_allocated_height())

    def _select(self, layer):
        """The other way round: it is chosen on the page"""
        if self.image.is_valid() and layer.is_valid() and self.chosen != [layer.get_id()]:
            self.image.set_selected_layers([layer])
            self.chosen = [layer.get_id()]
            # With the mouse one is there already: nothing may move under it, the next click would hit something else
            event = self.Gtk.get_current_event()
            self._show_row(self.rows[layer.get_id()], not event or event.type != self.Gdk.EventType.BUTTON_PRESS)
            Gimp.displays_flush()
        return False

    def _state(self):
        """What changes when somebody works on the page, or undoes something"""
        layers = list(_all(self.image.get_layers()))
        return ([layer.get_id() for layer in layers], [effect.get_id() for layer in layers for effect in layer.get_filters()],
                [(text_of(layer), _hex(layer.get_color())) for layer in texts(self.image)])

    def _look(self):
        """Somebody may have worked in the picture in the meantime"""
        if self.image.is_valid() and not self.waiting and self._state() != self.seen:
            self._fill()
        return False

    def _fill(self):
        where = 0 if self.only_hue else self.scrolled.get_vadjustment().get_value()
        for child in self.body.get_children() + self.foot.get_children():
            child.destroy()
        for picture in self.pictures:
            picture.close()
        self.pictures, self.rows, self.added = [], {}, {}
        self.colors = Colors(self.image)
        if not self.only_hue:
            self.design = design_again.Design.of(self.image)
            self._fill_texts()
            self._fill_pictures()
            self._fill_extras()
            if self.design:
                self._fill_page()
        self._fill_colors()
        import background_window                          # which needs this file too
        if not self.only_hue and background_window.find(self.image):
            self.body.pack_start(self._button(_("Change the _background…"), self._background), False, False, 4)
        self.body.show_all()
        self.foot.show_all()
        self.seen = self._state()
        # A field asks for another height until its lines are known. If that were corrected at the first key,
        # everything below would move under the mouse
        GLib.timeout_add(30, self._settle, self.body)
        if where:                                   # one goes on where one was, once the parts have their size
            GLib.timeout_add(90, lambda: self.scrolled.get_vadjustment().set_value(where))

    def _heading(self, text, place=None):
        (place or self.body).pack_start(self._label(text, 'create-heading', margin_top=6), False, False, 0)

    def _do(self, action, *values):
        """Changes the image, and says so if that fails"""
        page, display = self.window.get_window(), self.window.get_display()
        if page:                                    # many shapes take a second or two
            page.set_cursor(self.Gdk.Cursor.new_from_name(display, 'wait'))
            display.flush()
        try:
            action(*values)
        except (GLib.Error, OSError, RuntimeError) as error:
            Gimp.message(str(error))
        finally:
            Gimp.progress_end()                     # some files are converted first, which leaves its bar there
            if page:
                page.set_cursor(None)
        self.seen = self._state()

    def _background(self):
        import background_window
        window = background_window.Window(self.image)
        window.window.set_transient_for(self.window)
        window.window.set_modal(True)
        window.Gtk.main()                           # until that one is closed
        if self.image.is_valid():
            self._fill()

    def _more_pictures(self):
        """It asks where the picture should go"""
        window = picture_window.Window(self.image, self.window)
        window.Gtk.main()                           # until that one is closed
        if self.image.is_valid():
            self._fill()

    # Words

    def _name_of(self, name):
        return {'Kicker': _("Line above the title"), 'Subtitle': _("Line below the title")}.get(name) or _(name)

    def _fill_texts(self):
        found = [layer for layer in texts(self.image) if (_note(layer, design_builder.TEXT) or {}).get('person') is None]
        if not found and not self.design:
            return
        if self.design:                             # in the order of a form: when, where, details
            order = [field[0] for field in design_page.FIELDS]
            names = {layer.get_id(): (_note(layer, design_builder.TEXT) or {}).get('name', '').lower() for layer in found}
            found.sort(key=lambda layer: order.index(names[layer.get_id()]) if names[layer.get_id()] in order else len(order))
        self._heading(_("Words"))
        for layer in found:
            row = self.rows[layer.get_id()] = self._text_row(layer)
            self.body.pack_start(row, False, False, 0)
        if self.design:
            there = {(_note(layer, design_builder.TEXT) or {}).get('name') for layer in found}
            missing = [field for field in self.design.missing if field.capitalize() not in there]
            if missing:
                more = self.Gtk.MenuButton(label=_("+ Add a text"), halign=self.Gtk.Align.START)
                popover, inside = self.Gtk.Popover.new(more), self._box(spacing=2, margin=8)
                for field in missing:
                    inside.pack_start(self._button(self._name_of(field.capitalize()), lambda field=field: self._again(
                        self.design.add_field, field, _("Write here"))), False, False, 0)
                inside.show_all()
                popover.add(inside)
                more.set_popover(popover)
                self.body.pack_start(more, False, False, 0)

    def _text_row(self, layer, small=False):
        """small: one of many, without the buttons for its size"""
        Gtk = self.Gtk
        note = _note(layer, design_builder.TEXT) or {}
        row = self._box(spacing=2)
        line = self._box(False, 4)
        name = self._name_of(note['name']) if note.get('name') else layer.get_name()
        line.pack_start(self._label(name, 'create-dim', False, ellipsize=3), True, True, 0)
        room = self._button('', lambda: self._again(self.design.arrange), no_show_all=True)
        line.pack_start(room, False, False, 0)

        def offer():
            wish = wants_room(layer) if self.design and layer.is_valid() else None
            room.set_visible(bool(wish))
            (room.get_style_context().add_class if wish == 'small' else
             room.get_style_context().remove_class)('suggested-action')
            room.set_label(_("Close the gap") if wish == 'gap' else _("Make room"))
            room.set_tooltip_text(_("The page is arranged again, now that there are fewer words.") if wish == 'gap' else
                                  _("The words became small to fit. The page is arranged again, so that they are larger."))
        for sign, tip, factor in (('A−', _("Smaller"), 1 / 1.08), ('A+', _("Larger"), 1.08)) if not small else ():
            button = Gtk.Button(label=sign, relief=Gtk.ReliefStyle.NONE, tooltip_text=tip)
            button.connect('clicked', lambda _button, factor=factor: self._do(grow_text, layer, factor))
            line.pack_start(button, False, False, 0)
        row.pack_start(line, False, False, 0)
        view = Gtk.TextView(wrap_mode=Gtk.WrapMode.WORD_CHAR, accepts_tab=False, left_margin=6, right_margin=6,
                            top_margin=5, bottom_margin=5)
        view.get_accessible().set_name(name)
        buffer = view.get_buffer()
        buffer.set_text(written(layer))
        frame = Gtk.Frame()
        frame.add(view)
        row.pack_start(frame, False, False, 0)

        def later():
            self.waiting.pop(layer.get_id(), None)
            if layer.is_valid():
                self._do(set_text, layer, buffer.get_text(buffer.get_start_iter(), buffer.get_end_iter(), False))
                offer()
            return False

        def typed(_buffer):
            if layer.get_id() in self.waiting:
                GLib.source_remove(self.waiting[layer.get_id()][0])
            self.waiting[layer.get_id()] = GLib.timeout_add(250, later), later
        buffer.connect('changed', typed)
        offer()
        view.connect('focus-in-event', lambda *_args: self._select(layer))
        return row

    def _finish_typing(self):
        for number, later in list(self.waiting.values()):
            GLib.source_remove(number)
            later()

    # More and less

    def _again(self, action, *values, show=None):
        """The page is arranged again. show: what was added, a key of self.added"""
        self._finish_typing()
        if self.image.is_valid():
            # It is read again, because words may have changed since the window did
            self.design = design_again.Design.of(self.image) or self.design
            self._do(getattr(self.design, action.__name__), *values)
            self._fill()
            if show in self.added:
                GLib.timeout_add(150, lambda: self._show_row(self.added[show]) if show in self.added else None)

    def _small_button(self, sign, tip, action):
        button = self.Gtk.Button(label=sign, relief=self.Gtk.ReliefStyle.NONE, tooltip_text=tip)
        button.get_accessible().set_name(tip)
        button.connect('clicked', lambda _button: action())
        return button

    def _group_line(self, title, remove=None, up=None):
        """The name of a person or a day, with what can be done with all of it"""
        line = self._box(False, 2, margin_top=6)
        line.pack_start(self._label(title, 'create-heading', False), True, True, 0)
        if up:
            line.pack_start(self._small_button('↑', _("Move one place forward"), up), False, False, 0)
        if remove:
            line.pack_start(self._small_button('✕', _("Remove"), remove), False, False, 0)
        return line

    # Pictures and people

    def _fill_pictures(self):
        found, design = frames(self.image), self.design
        if not found and not (design and design.more_pictures):
            return
        first = design.first if design else None
        numbers = {frame.get_id(): (_note(frame, design_builder.PLACE) or {}).get('number') for frame in found}
        said = {}
        for layer in texts(self.image):
            note = _note(layer, design_builder.TEXT) or {}
            if note.get('person') is not None:
                said[note['name'], note['person']] = layer
        if found and first != 0:
            self._heading(_("Pictures") if len(found) > 1 and not first else _("Picture"))
        several = self._button(_("Add several pictures at once…"), self._several)
        if len(found) > 1:
            if first == 0:
                self._heading(_("People"))
            self.body.pack_start(several, False, False, 0)
        for place, frame in enumerate(found):
            picture = Picture(frame)
            self.pictures.append(picture)
            number = numbers[frame.get_id()]
            person = number - first if design and first is not None and number is not None and number >= first else None
            whole = self.rows[frame.get_id()] = self._box(spacing=4)
            if person == 0 and first:
                self._heading(_("People"))
            if person is not None or (design and design.most > 1 and number is not None):
                whole.pack_start(self._group_line(
                    _("Person %d") % (person + 1) if person is not None else _("Picture %d") % (place + 1),
                    (lambda number=number: self._again(self.design.remove_picture, number)) if design.less_pictures else None,
                    (lambda number=number: self._again(self.design.swap, number, number - 1))
                    if number > (first or 0) else None), False, False, 0)
            holder = self._box()
            self._show_picture(holder, picture, len(found) > 1)
            whole.pack_start(holder, False, False, 0)
            for name in ('Name', 'Role') if person is not None else ():
                layer = said.get((name, person))
                if layer:
                    whole.pack_start(self._text_row(layer, True), False, False, 0)
                    self.rows[layer.get_id()] = whole
            if person is not None:
                self.added['person', person] = whole
            else:
                self.added['picture', number] = whole
            if picture.layer:
                self.rows[picture.layer.get_id()] = whole
            self.body.pack_start(whole, False, False, 0)
        if design and design.most > 1:
            key = ('person', design.count - first) if first is not None else ('picture', design.count)
            more = self._button(_("+ Add a person") if first is not None else _("+ Add a picture place"),
                                lambda: self._again(self.design.add_picture, show=key))
            more.set_sensitive(design.more_pictures)
            more.set_tooltip_text(_("The page makes room for it.") if design.more_pictures else
                                  _("This template has room for %d.") % (design.most - (first or 0)))
            self.body.pack_start(more, False, False, 4)
        if design and design.most_parts:
            self._fill_plan(said)

    def _fill_plan(self, said):
        """What happens on each day or in each place"""
        self._heading(_("Programme"))
        for number in range(len(self.design.plan)):
            whole = self.added['part', number] = self._box(spacing=4)
            whole.pack_start(self._group_line(_("Day or place %d") % (number + 1), lambda number=number: self._again(
                self.design.remove_part, number)), False, False, 0)
            for name in design_again.PLAN:
                layer = said.get((name, number))
                if layer:
                    whole.pack_start(self._text_row(layer, True), False, False, 0)
                    self.rows[layer.get_id()] = whole
            self.body.pack_start(whole, False, False, 0)
        more = self._button(_("+ Add a day or a place"), lambda: self._again(
            self.design.add_part, show=('part', len(self.design.plan) - 1)))
        more.set_sensitive(self.design.more_parts)
        more.set_tooltip_text(_("The page makes room for it.") if self.design.more_parts else
                              _("This template has room for %d.") % self.design.most_parts)
        self.body.pack_start(more, False, False, 4)

    def _several(self):
        """They fill the empty places first, in the order in which one reads"""
        paths = self._choose_picture(_("Choose the pictures"), self.window, True)
        if paths:
            paths.sort(key=lambda path: [int(part) if part.isdigit() else part.casefold()
                                         for part in re.split(r'(\d+)', os.path.basename(path))])
            self._do(put_several, self.image, paths)
            self._fill()

    def _show_picture(self, holder, picture, many=False):
        for child in holder.get_children():
            child.destroy()
        line = self._box(False, 10)
        side = self._box(spacing=6, valign=self.Gtk.Align.CENTER)

        def choose():
            path = self._choose_picture(_("Choose a picture"), self.window)
            if path:
                self._do(picture.put, path)
                self._show_picture(holder, picture, many)

        def look():
            found = picture_window.choose(self.window)
            if found:
                self._do(picture.put, *found)
                self._show_picture(holder, picture, many)
        free = self._button(_("Free pictures…"), look)
        free.set_tooltip_text(_("Search for photos and museum art on the internet"))
        if picture.layer:
            pad = _Pad(self, picture)
            line.pack_start(pad.area, False, False, 0)
            side.pack_start(self._button(_("Another picture…"), choose), False, False, 0)
            side.pack_start(free, False, False, 0)

            def zoomed(value):
                self._do(picture.zoom, value)
                pad.refresh()
            box, _scale = self._slider(_("Zoom"), 1, 4, min(4, picture.place()[0]), zoomed)
            side.pack_start(box, False, False, 0)
        else:
            if many:                                # which one it is
                where = self.Gtk.Image.new_from_pixbuf(picture_window.spot(self.image, 'frame', picture.frame))
                where.set_tooltip_text(_("The blue place on the page"))
                line.pack_start(where, False, False, 0)
            side.pack_start(self._button(_("Add a picture…"), choose, True), False, False, 0)
            side.pack_start(free, False, False, 0)
        line.pack_start(side, True, True, 0)
        holder.pack_start(line, False, False, 0)
        if picture.layer:                           # in one line, next to the picture it would have to wrap
            holder.pack_start(self._label(_("Drag the picture to move it."), 'create-dim', False), False, False, 0)
        holder.show_all()

    # QR code and logo

    def _fill_extras(self):
        self._heading(_("QR code and logo"))
        problem = self._label('', 'create-dim')

        def changed(action, *values):
            try:
                self._do(action, *values)
            except ValueError:
                problem.set_text(design_extras.too_long())
                return
            self._fill()
        for layer in design_extras.codes(self.image) + design_extras.logos(self.image):
            code = bool(layer.get_parasite(design_extras.CODE))
            whole, line = self._box(spacing=2), self._box(False, 4)
            line.pack_start(self._label(_("QR code") if code else _("Logo"), 'create-dim', False), True, True, 0)
            for sign, tip, factor in (('−', _("Smaller"), 1 / 1.12), ('+', _("Larger"), 1.12)):
                line.pack_start(self._small_button(sign, tip, lambda layer=layer, factor=factor: changed(
                    design_extras.resize, layer, factor)), False, False, 0)
            line.pack_start(self._small_button('✕', _("Remove"), lambda layer=layer: changed(self._remove, layer)), False, False, 0)
            whole.pack_start(line, False, False, 0)
            if code:
                line = self._box(False, 4)
                entry = self.Gtk.Entry(text=design_extras.link_of(layer))
                entry.connect('activate', lambda entry, layer=layer: changed(design_extras.change_code, layer, entry.get_text()))
                line.pack_start(entry, True, True, 0)
                line.pack_start(self._button(_("Change"), lambda layer=layer, entry=entry: changed(
                    design_extras.change_code, layer, entry.get_text())), False, False, 0)
                whole.pack_start(line, False, False, 0)
            self.rows[layer.get_id()] = whole
            self.body.pack_start(whole, False, False, 0)
        line = self._box(False, 6)
        if not design_extras.codes(self.image):
            entry = self.Gtk.Entry(placeholder_text=_("Paste a link here for a QR code"))
            add = self._button(_("Add a QR code"), lambda: changed(design_extras.add_code, self.image, entry.get_text())
                               if entry.get_text().strip() else entry.grab_focus())
            entry.connect('activate', lambda _entry: add.clicked())
            self.body.pack_start(entry, False, False, 0)
            line.pack_start(add, False, False, 0)

        def logo():
            path = self._choose_picture(_("Choose the logo"), self.window, kind='logo')
            if path:
                changed(design_extras.add_logo, self.image, path)
        line.pack_start(self._button(_("Add a logo…"), logo), False, False, 0)
        self.body.pack_start(line, False, False, 0)
        self.body.pack_start(problem, False, False, 0)

    def _remove(self, layer):
        with _Step(self.image):
            self.image.remove_layer(layer)

    def _fill_page(self):
        self._heading(_("Page"))
        button = self._button(_("Arrange the page again"), lambda: self._again(self.design.arrange))
        self.body.pack_start(button, False, False, 0)
        self.body.pack_start(self._label(_("Closes gaps and makes room after you change the words. "
                                           "What you moved by hand goes back to its place."), 'create-dim'), False, False, 0)

    # Colors

    def _fill_colors(self):
        used = self.colors.used()
        self._heading(_("Colors"), self.foot)
        if used and not self.only_hue:
            self.swatches = self.Gtk.FlowBox(selection_mode=self.Gtk.SelectionMode.NONE, max_children_per_line=12,
                                             min_children_per_line=6, column_spacing=2, row_spacing=2)
            self.foot.pack_start(self._label(_("Click a color to change it everywhere."), 'create-dim'), False, False, 0)
            self.foot.pack_start(self.swatches, False, False, 0)
            self._show_swatches()
        many = self.Gtk.CheckButton(label=_("Pictures too"), active=not used)

        def turn(*_args):
            self._do(self.colors.turn, round(scale.get_value()), many.get_active())
            if used and not self.only_hue:
                self._show_swatches()
        box, scale = self._slider(_("Hue"), -180, 180, 0, turn,
                                  lambda angle: turned(self.colors.main, angle))
        scale.add_mark(0, self.Gtk.PositionType.BOTTOM, None)
        self.foot.pack_start(box, False, False, 0)
        many.connect('toggled', turn)
        if used and self.colors.pictures:
            self.foot.pack_start(many, False, False, 0)

    def _show_swatches(self):
        for child in self.swatches.get_children():
            child.destroy()
        for color in self.colors.used():
            rgba = self.Gdk.RGBA()
            rgba.parse(color)
            button = self.Gtk.ColorButton(rgba=rgba, title=_("Another color"), tooltip_text=_("Another color"))

            def chosen(widget, old=color):
                new = widget.get_rgba()
                new = '#' + ''.join('%02x' % round(255 * part) for part in (new.red, new.green, new.blue))
                if new != old:
                    self._do(self.colors.replace, old, new)
                    self._show_swatches()
            button.connect('color-set', chosen)
            self.swatches.add(button)
        self.swatches.show_all()


class _Pad:
    """The whole picture, with what is outside of the frame in the dark. It is moved with the mouse."""

    def __init__(self, window, picture):
        Gtk, Gdk = window.Gtk, window.Gdk
        self.window, self.picture, self.Gdk = window, picture, Gdk
        self.area = Gtk.DrawingArea(width_request=PAD, height_request=PAD * 3 // 4)
        self.area.add_events(Gdk.EventMask.BUTTON_PRESS_MASK | Gdk.EventMask.BUTTON_RELEASE_MASK |
                             Gdk.EventMask.POINTER_MOTION_MASK)
        self.area.get_accessible().set_name(_("Drag the picture to move it."))
        self.area.connect('draw', self._draw)
        self.area.connect('button-press-event', self._press)
        self.area.connect('motion-notify-event', self._motion)
        self.area.connect('button-release-event', self._release)
        self.area.connect('realize', lambda area: area.get_window().set_cursor(
            Gdk.Cursor.new_from_name(area.get_display(), 'grab')))
        self.start = None
        self.refresh()

    def refresh(self):
        layer = self.picture.layer
        self.zoom, self.across, self.down = self.picture.place()
        self.width, self.height = layer.get_width(), layer.get_height()
        scale = min(PAD / self.width, PAD * 3 / 4 / self.height)
        self.thumb = layer.get_thumbnail(max(1, round(self.width * scale)), max(1, round(self.height * scale)),
                                         Gimp.PixbufTransparency.KEEP_ALPHA)
        self.area.queue_draw()

    def _seen(self):
        """What the frame shows, on the small picture"""
        _x, _y, w, h = self.picture.box
        a, b = self.thumb.get_width(), self.thumb.get_height()
        wide, tall = w / self.width * a, h / self.height * b
        return self.across * a - wide / 2, self.down * b - tall / 2, wide, tall

    def _draw(self, area, cr):
        cr.translate((area.get_allocated_width() - self.thumb.get_width()) / 2,
                     (area.get_allocated_height() - self.thumb.get_height()) / 2)
        self.Gdk.cairo_set_source_pixbuf(cr, self.thumb, 0, 0)
        cr.paint()
        x, y, w, h = self._seen()
        cr.set_source_rgba(0, 0, 0, 0.6)
        cr.rectangle(0, 0, self.thumb.get_width(), self.thumb.get_height())
        cr.rectangle(x + w, y, -w, h)               # the other way round, to leave it out
        cr.fill()
        cr.set_source_rgb(1, 1, 1)
        cr.set_line_width(2)
        cr.rectangle(x + 1, y + 1, w - 2, h - 2)
        cr.stroke()

    def _press(self, _area, event):
        self.start = event.x, event.y, self.across, self.down
        return True

    def _motion(self, _area, event):
        """The bright part follows the hand"""
        if not self.start:
            return False
        x, y, across, down = self.start
        _a, _b, wide, tall = self._seen()
        a, b = self.thumb.get_width(), self.thumb.get_height()
        self.across = min(1 - wide / a / 2, max(wide / a / 2, across + (event.x - x) / a))
        self.down = min(1 - tall / b / 2, max(tall / b / 2, down + (event.y - y) / b))
        self.area.queue_draw()
        return True

    def _release(self, _area, _event):
        if self.start:
            self.start = None
            self.window._do(self.picture.move, self.across, self.down)
            self.refresh()
        return True


def run_after(image):
    """After a template was opened"""
    if image and image.is_valid() and wanted():
        Window(image).Gtk.main()


def _run(procedure, run_mode, image, _drawables, _config, _data):
    if run_mode != Gimp.RunMode.INTERACTIVE:
        return procedure.new_return_values(Gimp.PDBStatusType.CALLING_ERROR,
                                           GLib.Error('This procedure only works interactively.'))
    Window(image, procedure.get_name() == HUE_PROC_NAME).Gtk.main()
    return procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())


def create_procedure(plug_in, name):
    procedure = Gimp.ImageProcedure.new(plug_in, name, Gimp.PDBProcType.PLUGIN, _run, None)
    mask = Gimp.ProcedureSensitivityMask
    procedure.set_sensitivity_mask(mask.DRAWABLE | mask.DRAWABLES | mask.NO_DRAWABLES)
    procedure.set_attribution('GIMPCraft', 'GIMPCraft', '2026')
    if name == HUE_PROC_NAME:
        procedure.set_documentation(_("Turn all colors at once, like from blue to green"),
                                    _("Colors stay as light as they are, so that words can still be read. "
                                      "Pictures get an effect that can be taken away."), name)
        procedure.set_menu_label(_("H_ue..."))
        procedure.add_menu_path('<Image>/Colors')
    else:
        procedure.set_documentation(_("Change the words, pictures and colors of a design"),
                                    _("For templates and every other image with texts and frames."), name)
        procedure.set_menu_label(_("_Easy Edit..."))
        procedure.add_menu_path('<Image>/Edit')
    return procedure
