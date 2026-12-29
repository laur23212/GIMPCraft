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


"""What a poster often needs on top of its design: a QR code and a logo.

exports: PROC_NAME, create_procedure, codes, logos, link_of, new_picture, add_code, change_code, add_logo, resize, make_room
used_by: easy_edit.py, design_again.py, local-ai.py
rules:   dark squares on white with an empty edge of four squares, whatever the colors of the design are: phones need that.
         Both go where nothing else is, and people can drag them away.
agent:   claude-opus-5-6 | anthropic | 2026-12-29 | created
"""

import re

import gi
gi.require_version('Gimp', '3.0')
gi.require_version('GdkPixbuf', '2.0')
from gi.repository import GdkPixbuf, Gimp, GLib

import background_art
import design_builder
import qr_code
import window_parts

def _(message): return GLib.dgettext(None, message)

PROC_NAME = 'python-fu-qr-code'
CODE, LOGO = 'gimpcraft-qr-code', 'gimpcraft-logo'
EDGE = 4


def _with(image, name):
    import easy_edit                                # which needs this file too
    return [layer for layer in easy_edit._all(image.get_layers()) if layer.get_parasite(name)]


def codes(image):
    return _with(image, CODE)


def logos(image):
    return _with(image, LOGO)


def link_of(layer):
    import easy_edit
    return (easy_edit._note(layer, CODE) or {}).get('text', '')


def complete(text):
    """A phone only opens a link that begins with https://"""
    text = text.strip()
    if re.fullmatch(r'[\w-]+(\.[\w-]+)+([/?#]\S*)?', text) and not re.fullmatch(r'[\d.]+', text):
        return 'https://' + text
    if re.fullmatch(r'[^\s@/:]+@[\w-]+(\.[\w-]+)+', text):
        return 'mailto:' + text
    return text


# ---- Where nothing is ----------------------------------------------------------

def _box(layer):
    _ok, x, y = layer.get_offsets()
    return x, y, layer.get_width(), layer.get_height()


def _taken(image, without=None):
    """(boxes that must stay free, boxes of which an edge should not be crossed)"""
    import easy_edit
    page, words, shapes, inside = image.get_width() * image.get_height(), [], [], set()
    own = codes(image) + logos(image)
    for frame in easy_edit.frames(image):
        box = easy_edit.Picture(frame).box
        (words if box[2] * box[3] < 0.45 * page else shapes).append(box)
        inside |= {layer.get_id() for layer in easy_edit._all(frame.get_children())} | {frame.get_id()}
    for layer in own:
        inside |= {child.get_id() for child in easy_edit._all(layer.get_children() if layer.is_group() else [])}
        if without is None or layer.get_id() != without.get_id():
            words.append(_box(layer))
    for layer in easy_edit._all(image.get_layers()):
        if layer.get_id() in inside or not layer.get_visible():
            continue
        if layer.is_text_layer():
            words.append(_box(layer))
        elif layer.is_vector_layer() and layer.get_parasite(design_builder.COLOR):
            shapes.append(_box(layer))
    return words, shapes


def _meet(a, b, gap=0):
    return a[0] < b[0] + b[2] + gap and b[0] < a[0] + a[2] + gap and a[1] < b[1] + b[3] + gap and b[1] < a[1] + a[3] + gap


def _within(a, b, gap):
    return a[0] >= b[0] + gap and a[1] >= b[1] + gap and a[0] + a[2] <= b[0] + b[2] - gap and a[1] + a[3] <= b[1] + b[3] - gap


def free_place(image, shape, sizes, top=False, without=None):
    """(x, y, width, height) in a corner or beside the words, or None. shape: width / height; sizes: heights in
    parts of the shorter side, the best one first"""
    wide, tall = image.get_width(), image.get_height()
    unit = min(wide, tall) / 100
    words, shapes = _taken(image, without)
    if top:                                         # best in the corner, beside the first line
        sizes = [size for size in (9, 7.5, 6.5, 5.5, 4.8) if size <= sizes[0]] + list(sizes)
    for number, size in enumerate(sizes):
        h = size * unit
        w = h * shape
        rows = [y * unit for y in range(4, int((tall - h) / unit) - 3)]
        rows = rows if top else rows[::-1]
        corner = [y / 2 for y in range(6, 32)] if top and number < 5 and size <= 9 else []
        for part in ([y * unit for y in corner],) if corner else (
                rows[:max(1, len(rows) * 2 // 5)], rows):           # rather smaller than in the middle of the page
            for y in part:
                x = wide - w - 5 * unit
                while x >= 5 * unit:
                    box = (x, y, w, h)
                    if not any(_meet(box, other, 1.5 * unit) for other in words) and not any(
                            _meet(box, other, 1.5 * unit) and not _within(box, other, 1.5 * unit) for other in shapes):
                        return box
                    x -= 1.5 * unit
            if size != sizes[-1]:
                break
    return None


def _put(image, shape, sizes, top=False, without=None):
    found = free_place(image, shape, sizes, top, without)
    if found:
        return found
    unit = min(image.get_width(), image.get_height()) / 100         # nowhere: it can be dragged from the corner
    h = sizes[-1] * unit
    return image.get_width() - h * shape - 5 * unit, 5 * unit if top else image.get_height() - h - 5 * unit, h * shape, h


# ---- QR codes -------------------------------------------------------------------

def _draw_code(image, text, x, y, size):
    grid = qr_code.matrix(text)
    whole = len(grid) + 2 * EDGE
    step = max(1, round(size / whole))              # whole pixels, or thin lines would be seen between the squares
    x, y = round(x), round(y)
    group = Gimp.GroupLayer.new(image, _("QR code"))
    image.insert_layer(group, None, 0)

    def box(a, b, w, h):
        return [('M', a, b), ('L', a + w, b), ('L', a + w, b + h), ('L', a, b + h), ('Z',)]
    path = []
    for row, line in enumerate(grid):
        start = None
        for column, on in enumerate(line + [False]):
            if on and start is None:
                start = column
            elif not on and start is not None:
                path += box(x + (EDGE + start) * step, y + (EDGE + row) * step, (column - start) * step, step)
                start = None
    for name, color, shape in ((_("White"), '#ffffff', box(x, y, whole * step, whole * step)), (_("Squares"), '#000000', path)):
        design_builder.vector(image, group, name, {'color': color, 'width': 0, 'opacity': 100}, shape)
    group.set_expanded(False)
    design_builder.write_note(group, CODE, {'text': text})
    return group


def add_code(image, text):
    import design_again
    import easy_edit
    text = complete(text)
    qr_code.matrix(text)                            # raises ValueError before anything is changed
    with easy_edit._Step(image):
        design = design_again.Design.of(image)
        if design and design.can_place_code:
            place = design.arrange(code=True)       # the page makes room
            group = _draw_code(image, text, place['x'], place['y'], place['width'])
            image.set_selected_layers([group])
            return group
        x, y, size, _h = _put(image, 1, (17, 15, 13, 11, 10))
        group = _draw_code(image, text, x, y, size)
        image.set_selected_layers([group])
    return group


def change_code(group, text=None, factor=1.0):
    """The same one with another link or size, around the same middle"""
    import easy_edit
    image, (x, y, w, h) = group.get_image(), _box(group)
    text = complete(text) if text is not None else link_of(group)
    qr_code.matrix(text)
    size = min(w, h) * factor
    with easy_edit._Step(image):
        position = image.get_item_position(group)
        image.remove_layer(group)
        new = _draw_code(image, text, *_on_page(image, x + (w - size) / 2, y + (h - size) / 2, size, size), size)
        image.reorder_item(new, None, position)
        image.set_selected_layers([new])
    return new


def _on_page(image, x, y, w, h):
    return max(0, min(image.get_width() - w, x)), max(0, min(image.get_height() - h, y))


# ---- Logos -----------------------------------------------------------------------

def add_logo(image, path):
    import easy_edit
    try:
        picture = GdkPixbuf.Pixbuf.new_from_file_at_size(path, 2000, 2000) if path.lower().endswith(('.svg', '.svgz')) \
            else design_builder.load_picture(path)
    except GLib.Error:
        picture = design_builder.load_picture(path)
    shape = picture.get_width() / picture.get_height()
    most = min(1.0, 3 / shape)                      # a long one is not as tall
    with easy_edit._Step(image):
        x, y, w, h = _put(image, shape, [size * most for size in (11, 9, 7.5, 6)], top=True)
        layer = Gimp.Layer.new_from_pixbuf(image, _("Logo"), picture.scale_simple(
            max(1, round(w)), max(1, round(h)), GdkPixbuf.InterpType.HYPER), 100, Gimp.LayerMode.NORMAL, 0, 0)
        image.insert_layer(layer, None, 0)
        layer.set_offsets(round(x), round(y))
        design_builder.write_note(layer, LOGO, {})
        design_builder.keep_original(layer, path)
        image.set_selected_layers([layer])
    return layer


def _source(layer):
    import base64
    try:
        loader = GdkPixbuf.PixbufLoader()
        loader.write(base64.b64decode(bytes(layer.get_parasite(design_builder.ORIGINAL).get_data())))
        loader.close()
        return loader.get_pixbuf()
    except (AttributeError, GLib.Error):
        return None


def resize(layer, factor):
    """Larger or smaller around the same middle"""
    import easy_edit
    if layer.get_parasite(CODE):
        return change_code(layer, factor=factor)
    image, (x, y, w, h) = layer.get_image(), _box(layer)
    wide, tall = max(4, round(w * factor)), max(4, round(h * factor))
    with easy_edit._Step(image):
        source = _source(layer)
        if source and abs(source.get_width() / source.get_height() * h / w - 1) < 0.05:     # it stays sharp
            new = Gimp.Layer.new_from_pixbuf(image, _("Logo"), source.scale_simple(wide, tall, GdkPixbuf.InterpType.HYPER),
                                             100, Gimp.LayerMode.NORMAL, 0, 0)
            image.insert_layer(new, layer.get_parent(), image.get_item_position(layer))
            for name in (LOGO, design_builder.ORIGINAL):
                new.attach_parasite(layer.get_parasite(name))
            image.remove_layer(layer)
            new.set_name(_("Logo"))
            layer = new
        else:
            layer.scale(wide, tall, True)
        layer.set_offsets(*map(round, _on_page(image, x + (w - wide) / 2, y + (h - tall) / 2, wide, tall)))
        image.set_selected_layers([layer])
    return layer


def _move(layer, x, y):
    _ok, a, b = layer.get_offsets()
    if layer.is_group():
        layer.transform_translate(round(x) - a, round(y) - b)
    else:
        layer.set_offsets(round(x), round(y))


def make_room(image, place=None):
    """After the page was arranged again: they move if something is now in their place.
    place: the one that the layout has for a QR code"""
    unit = min(image.get_width(), image.get_height()) / 100
    for number, layer in enumerate(codes(image) + logos(image)):
        if place and number == 0 and layer.get_parasite(CODE):
            layer = change_code(layer, factor=place['width'] / layer.get_width())
            _move(layer, place['x'] + (place['width'] - layer.get_width()) / 2, place['y'] + (place['height'] - layer.get_height()) / 2)
            continue
        box, (words, shapes) = _box(layer), _taken(image, layer)
        if not any(_meet(box, other) for other in words):
            continue
        size = box[3] / unit
        code = bool(layer.get_parasite(CODE))
        found = free_place(image, box[2] / box[3], [size * part for part in (1, 0.88, 0.76, 0.66)], not code, layer)
        if found:
            if found[3] < 0.97 * box[3]:
                layer = resize(layer, found[3] / box[3])
            _move(layer, *found[:2])


# ---- The command -------------------------------------------------------------------

def too_long():
    return _("Write a link or a text of up to %d letters.") % qr_code.MOST


def new_picture(text):
    """Only the code, as a picture of its own"""
    whole = len(qr_code.matrix(complete(text))) + 2 * EDGE
    size = whole * max(1, 1200 // whole)
    image = Gimp.Image.new(size, size, Gimp.ImageBaseType.RGB)
    image.undo_disable()
    image.set_selected_layers([_draw_code(image, complete(text), 0, 0, size)])
    image.undo_enable()
    return image


def is_link(text):
    return bool(re.fullmatch(r'(https?://|www\.)\S+', (text or '').strip())) and len(text.encode()) <= qr_code.MOST


class Window(window_parts.Parts):
    """One line for the link, and the code that belongs to it. image: None if no picture is open"""

    SIZE = 200

    def __init__(self, image):
        super().__init__(PROC_NAME)
        self.image, self.grid = image, None
        self.found = self._chosen(image) if image else None
        self.window = self._new_window(_("QR Code"), PROC_NAME, 440, 120)
        page = self._box(spacing=10, margin=14)
        self.window.add(page)
        page.pack_start(self._label(_("Paste a link here. The code is drawn for you, people scan it with the camera "
                                      "of their phone.")), False, False, 0)
        line = self._box(False, 6)
        self.entry = self.Gtk.Entry(text=link_of(self.found) if self.found else '', activates_default=True, hexpand=True,
                                    placeholder_text=_("Link, for example: university.edu/register"))
        self.entry.connect('changed', lambda _entry: self._show())
        line.pack_start(self.entry, True, True, 0)
        line.pack_start(self._button(_("_Paste"), lambda: self._paste(True)), False, False, 0)
        page.pack_start(line, False, False, 0)
        self.area = self.Gtk.DrawingArea(width_request=self.SIZE, height_request=self.SIZE, halign=self.Gtk.Align.CENTER)
        self.area.connect('draw', self._draw)
        page.pack_start(self.area, False, False, 0)
        self.note = self._label('', 'create-dim', xalign=0.5, justify=self.Gtk.Justification.CENTER, selectable=False)
        self.note.set_line_wrap_mode(2)             # a link has no spaces
        page.pack_start(self.note, False, False, 0)
        line = self._box(False, 8)
        self.main = self._button(_("_Change the QR code") if self.found else _("_Add the QR code"), self._use, True)
        self.buttons = [self.main]
        line.pack_end(self.main, False, False, 0)
        if self.found:
            self.buttons.append(self._button(_("Add _another one"), lambda: self._use(True)))
            line.pack_end(self.buttons[1], False, False, 0)
        line.pack_end(self._button(_("_Cancel"), self.window.destroy), False, False, 0)
        page.pack_start(line, False, False, 0)
        self.main.set_can_default(True)
        self.window.set_default(self.main)
        self._show()
        self.window.show_all()
        if not self.found:
            self._paste(False)

    @staticmethod
    def _chosen(image):
        """The code that is selected, else the only one"""
        found = codes(image)
        chosen = {layer.get_id() for layer in image.get_selected_layers()}
        return next((layer for layer in found if layer.get_id() in chosen or any(
            child.get_id() in chosen for child in layer.get_children())), found[0] if len(found) == 1 else None)

    def _paste(self, asked):
        """Without being asked only a link that was copied, nothing else that may be in there"""
        def came(_clipboard, text):
            text = (text or '').strip()
            if text and (asked or is_link(text) and not self.entry.get_text()):
                self.entry.set_text(text)
                self.entry.grab_focus()             # selects it: who types something else replaces it
        self.Gtk.Clipboard.get(self.Gdk.SELECTION_CLIPBOARD).request_text(came)

    def _show(self):
        text = complete(self.entry.get_text())
        try:
            self.grid = qr_code.matrix(text) if text else None
            self.note.set_text(_("Opens %s") % text if re.match('https?://', text) else text)
        except ValueError:
            self.grid = None
            self.note.set_text(too_long())
        for button in self.buttons:
            button.set_sensitive(bool(self.grid))
        self.area.queue_draw()

    def _draw(self, _area, cr):
        cr.set_source_rgba(1, 1, 1, 1 if self.grid else 0.08)
        cr.paint()
        if self.grid:
            whole = len(self.grid) + 2 * EDGE
            step = max(1, self.SIZE // whole)
            start = (self.SIZE - whole * step) // 2 + EDGE * step
            cr.set_source_rgb(0, 0, 0)
            for row, line in enumerate(self.grid):
                for column, on in enumerate(line):
                    if on:
                        cr.rectangle(start + column * step, start + row * step, step, step)
            cr.fill()

    def _use(self, another=False):
        text = self.entry.get_text()
        if self.image is None:
            Gimp.Display.new(new_picture(text))
        elif self.found and not another:
            change_code(self.found, text)
        else:
            add_code(self.image, text)
        Gimp.displays_flush()
        self.window.destroy()


def _run(procedure, run_mode, image, _drawables, _config, _data):
    if run_mode != Gimp.RunMode.INTERACTIVE:
        return procedure.new_return_values(Gimp.PDBStatusType.CALLING_ERROR,
                                           GLib.Error('This procedure only works interactively.'))
    Window(image).Gtk.main()
    return procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())


def create_procedure(plug_in):
    procedure = Gimp.ImageProcedure.new(plug_in, PROC_NAME, Gimp.PDBProcType.PLUGIN, _run, None)
    procedure.set_sensitivity_mask(Gimp.ProcedureSensitivityMask.ALWAYS)
    procedure.set_documentation(_("Add a QR code that opens a link, or change the one that is there"),
                                _("It is made on this computer and works forever, no website is needed for it."), PROC_NAME)
    procedure.set_menu_label(_("_QR Code..."))
    procedure.set_attribution('GIMPCraft', 'GIMPCraft', '2026')
    procedure.add_menu_path('<Image>/Edit')
    return procedure
