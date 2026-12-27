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

"""Backgrounds: drawn ones that fit every page, with sliders for what is on them.

exports: PROC_NAME, create_procedure, Window, find, own_folder, save_own
used_by: local-ai.py, easy_edit.py
rules:   background_art.py knows what they look like, this only shows and places them. The group in the image
         remembers its settings, so that they can be changed later, also after the page has got another size.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import json
import os
import random
import re
import unicodedata

import gi
gi.require_version('Gimp', '3.0')
from gi.repository import Gimp, GLib, GObject

import background_art
import design_builder
import design_layouts as dl
import window_parts
from design_page import strongest, turned

def N_(message): return message
def _(message): return GLib.dgettext(None, message)

PROC_NAME = 'python-fu-backgrounds'
SIZES = tuple(entry[:5] for entry in dl.FORMATS) + (
    ('square', N_("Square"),        2000, 2000, 300),
    ('card',   N_("Business card"), 1004, 650, 300),        # 85 x 55 mm
    ('large',  N_("Large banner, 3 x 1 m"), 9000, 3000, 76),
)
SLIDERS = (('amount', N_("How many")), ('size', N_("How large")), ('free', N_("Free space for words")))
CARD, PREVIEW = 118, 560


def own_folder():
    return os.path.join(Gimp.directory(), 'backgrounds')


def find(image):
    """(group, data, settings) of the background in an image, or None"""
    for layer in image.get_layers():
        parasite = layer.get_parasite(design_builder.BACKGROUND)
        if parasite:
            try:
                saved = json.loads(bytes(parasite.get_data()).decode())
                return layer, background_art.read(json.dumps(saved['data'])), saved['settings']
            except (ValueError, KeyError, TypeError, background_art.BackgroundError):
                continue
    return None


def put(image, data, settings, old=None):
    """Into an image that is open: in place of the old one, or below everything but the lowest layer"""
    image.undo_group_start()
    try:
        layers = image.get_layers()
        if old:
            position = image.get_item_position(old)
        elif settings['fill']:
            position = max(0, len(layers) - 1)
        else:
            chosen = [layer for layer in image.get_selected_layers() if layer.get_parent() is None]
            position = image.get_item_position(chosen[0]) if chosen else 0
        group = design_builder.add_background(image, data, settings, None, position)
        if old:
            image.remove_layer(old)
            group.set_name(design_builder.background_name(data))        # it was taken until now
        image.set_selected_layers([group])
    finally:
        image.undo_group_end()
    return group


def new_image(data, settings, width, height, resolution):
    image = Gimp.Image.new(width, height, Gimp.ImageBaseType.RGB)
    image.undo_disable()
    image.set_resolution(resolution, resolution)
    design_builder.add_background(image, data, dict(settings, fill=True), None, 0)
    image.undo_enable()
    image.clean_all()
    return image


def save_own(name, data, settings):
    """A JSON file with these colors and sliders. Returns its path."""
    plain = ''.join(letter for letter in unicodedata.normalize('NFD', name.lower()) if not unicodedata.combining(letter))
    short = re.sub('[^a-z0-9]+', '-', plain).strip('-')[:32] or 'background'
    known, number, ident = {entry['id'] for entry in background_art.load([own_folder()])}, 2, short
    while ident in known:
        ident, number = '%s-%d' % (short, number), number + 1
    look = {'name': {'en': name[:60]}, 'colors': settings['colors']}
    saved = dict(data, id=ident, name={'en': name[:60]}, order=0, seed=settings['seed'], looks=[look] + data['looks'][:11],
                 start={key: settings[key] for key in background_art.SLIDERS})
    text = json.dumps(saved, ensure_ascii=False, indent=1)
    background_art.read(text)
    os.makedirs(own_folder(), exist_ok=True)
    path = os.path.join(own_folder(), ident + '.json')
    with open(path, 'w', encoding='utf-8') as file:
        file.write(text)
    return path


class Window(window_parts.Parts):
    def __init__(self, image=None):
        super().__init__(PROC_NAME)
        Gtk = self.Gtk
        self.image = image if image and image.is_valid() else None
        self.old = None
        self.all = background_art.load([own_folder()])
        self.data, self.settings = self.all[0], None
        found = find(self.image) if self.image else None
        if found:
            self.old, data, settings = found
            self.data = data
            self.settings = background_art.settings_of(data, settings)
            if data['id'] not in {entry['id'] for entry in self.all}:
                self.all.insert(0, data)
        self.settings = self.settings or background_art.settings_of(self.data)
        self.base, self.hue, self.redraw_id = dict(self.settings['colors']), 0, 0
        self.page = (self.image.get_width(), self.image.get_height(), 72) if self.image else SIZES[0][2:5]
        self.here = self.image is not None

        self.window = self._new_window(_("Backgrounds"), PROC_NAME, 1080, 760)
        self.window.connect('destroy', lambda _window: GLib.source_remove(self.redraw_id) if self.redraw_id else None)
        whole = self._box(spacing=10, margin=14)
        self.window.add(whole)
        columns = self._box(False, 14)
        whole.pack_start(columns, True, True, 0)

        self.cards = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=2, min_children_per_line=2,
                                 homogeneous=True, valign=Gtk.Align.START)
        left = self._scrolled(self.cards)
        left.set_size_request(300, -1)
        columns.pack_start(left, False, False, 0)
        self.preview = Gtk.DrawingArea(hexpand=True, vexpand=True)
        self.preview.connect('draw', self._draw)
        self.preview.connect('size-allocate', lambda *_args: self._changed())
        columns.pack_start(self.preview, True, True, 0)
        self.side = self._box(spacing=8, width_request=230)
        columns.pack_start(self._scrolled(self.side), False, False, 0)

        line = self._box(False, 8)
        self.note = self._label(_("Everything on it stays a layer that you can move, color or delete."), 'create-dim')
        line.pack_start(self.note, True, True, 0)
        line.pack_start(self._button(_("_Close"), self.window.destroy), False, False, 0)
        self.main = self._button('', self._create, True)
        line.pack_start(self.main, False, False, 0)
        whole.pack_start(line, False, False, 0)
        self.shown = None
        self._fill_cards()
        self._fill_side()
        self.window.show_all()
        self._name_button()

    # ---- What there is to choose ----------------------------------------------

    def _shape(self):
        """The size of a page as large as a card"""
        width, height = self.page[:2]
        scale = CARD / max(width, height)
        return width, height, scale

    def _fill_cards(self):
        for child in self.cards.get_children():
            child.destroy()
        width, height, scale = self._shape()

        def card(entry):
            box = self._box(spacing=4)
            data = next(data for data in self.all if data['id'] == entry[0])
            marks = background_art.arrange(data, width, height)
            box.pack_start(self.Gtk.Image.new_from_pixbuf(design_builder.svg_pixbuf(marks, width, height, scale)), False, False, 0)
            box.pack_start(self._label(entry[1], wrap=False, xalign=0.5), False, False, 0)
            return box
        entries = [(data['id'], design_builder.background_name(data)) for data in self.all]
        self.filling = True
        self._choices(entries, card, self.data['id'], self._choose, self.cards)
        self.filling = False
        self.cards.show_all()

    def _choose(self, name):
        self.data = next(data for data in self.all if data['id'] == name)
        fill = self.settings['fill']
        self.settings = dict(background_art.settings_of(self.data), fill=fill)
        self.base, self.hue = dict(self.settings['colors']), 0
        self._fill_side()
        self._changed()

    def _fill_side(self):
        Gtk = self.Gtk
        for child in self.side.get_children():
            child.destroy()
        side = self.side
        side.pack_start(self._label(_("Colors"), 'create-heading'), False, False, 0)
        looks = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=6)
        for look in self.data['looks']:
            button = Gtk.Button(relief=Gtk.ReliefStyle.NONE, tooltip_text=design_builder.in_language(look['name']))
            button.get_accessible().set_name(design_builder.in_language(look['name']))
            button.add(self._stripes(list(look['colors'].values())))
            button.connect('clicked', lambda _button, colors=look['colors']: self._take_colors(colors))
            looks.add(button)
        side.pack_start(looks, False, False, 0)
        box, self.hue_scale = self._slider(_("Hue"), -180, 180, self.hue, self._turn,
                                           lambda angle: turned(strongest(self.base.values()), angle))
        side.pack_start(box, False, False, 0)
        self.single = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=6, min_children_per_line=4)
        side.pack_start(self._label(_("Click a color to change it."), 'create-dim'), False, False, 0)
        side.pack_start(self.single, False, False, 0)
        self._show_colors()

        for name, title in SLIDERS:
            if name in self.data['sliders']:
                least, most, _usual = background_art.SLIDERS[name]
                box, _scale = self._slider(_(title), least, most, self.settings[name],
                                           lambda value, name=name: self._set(name, value))
                side.pack_start(box, False, False, 0)
        side.pack_start(self._button(_("Another _arrangement"), lambda: self._set('seed', random.randrange(1, 10 ** 6))),
                        False, False, 4)

        side.pack_start(self._label(_("Where?"), 'create-heading'), False, False, 0)
        sizes = Gtk.ComboBoxText()
        if self.image:
            sizes.append('here', _("In the picture that is open"))
        for entry in SIZES:
            sizes.append(entry[0], _("New: %s") % _(entry[1]))
        sizes.append('own', _("New: my own size"))
        sizes.set_active_id('here' if self.here else getattr(self, 'size', SIZES[0][0]))
        own = self._box(False, 4, no_show_all=True)
        self.width, self.height = (Gtk.SpinButton.new_with_range(50, 30000, 10) for _i in range(2))
        for spin, value, name in ((self.width, self.page[0], _("Width")), (self.height, self.page[1], _("Height"))):
            spin.set_value(value)
            spin.get_accessible().set_name(name)
            spin.connect('value-changed', lambda _spin: self._set_page('own'))
            spin.show()
            own.pack_start(spin, True, True, 0)
        own.set_visible(getattr(self, 'size', '') == 'own' and not self.here)

        def sized(_combo):
            name = sizes.get_active_id()
            own.set_visible(name == 'own')
            fill.set_visible(name == 'here')
            self._set_page(name)
        sizes.connect('changed', sized)
        side.pack_start(sizes, False, False, 0)
        side.pack_start(own, False, False, 0)
        fill = Gtk.CheckButton(label=_("With the colored page"), active=self.settings['fill'], no_show_all=True,
                               tooltip_text=_("Without it, only the shapes are put on your picture"))
        fill.connect('toggled', lambda button: self._set('fill', button.get_active()))
        fill.set_visible(self.here)
        side.pack_start(fill, False, False, 0)
        side.pack_start(self._button(_("_Keep my version…"), self._save), False, False, 8)
        side.show_all()

    def _stripes(self, colors):
        area = self.Gtk.DrawingArea(width_request=40, height_request=24)

        def draw(_area, cr):
            for number, color in enumerate(colors[:4]):
                cr.set_source_rgb(*[int(color[i:i + 2], 16) / 255 for i in (1, 3, 5)])
                cr.rectangle(number * 10, 0, 10, 24)
                cr.fill()
        area.connect('draw', draw)
        return area

    def _show_colors(self):
        for child in self.single.get_children():
            child.destroy()
        for name, color in self.settings['colors'].items():
            if name == 'words':
                continue                            # for the words of templates
            rgba = self.Gdk.RGBA()
            rgba.parse(color)
            button = self.Gtk.ColorButton(rgba=rgba, title=_("Another color"), tooltip_text=_("Another color"))

            def chosen(widget, name=name):
                new = widget.get_rgba()
                self.base = dict(self.settings['colors'])
                self.base[name] = '#' + ''.join('%02x' % round(255 * part) for part in (new.red, new.green, new.blue))
                self._take_colors(self.base)
            button.connect('color-set', chosen)
            self.single.add(button)
        self.single.show_all()

    def _take_colors(self, colors):
        self.base, self.hue = dict(colors), 0
        self.filling = True
        self.hue_scale.set_value(0)
        self.filling = False
        self.settings['colors'] = dict(colors)
        self._show_colors()
        self._changed()

    def _turn(self, angle):
        self.hue = angle
        self.settings['colors'] = {name: turned(color, angle) for name, color in self.base.items()}
        self._show_colors()
        self._changed()

    def _set(self, name, value):
        self.settings[name] = value
        self._changed()

    def _set_page(self, name):
        self.here = name == 'here'
        if self.here:
            self.page = (self.image.get_width(), self.image.get_height(), 72)
        elif name == 'own':
            self.page = (self.width.get_value_as_int(), self.height.get_value_as_int(), 300)
        else:
            self.page = dl.find(SIZES, name)[2:5]
        if not self.here:
            self.size = name
        self._name_button()
        self._fill_cards()
        self._changed()

    def _name_button(self):
        self.main.set_label(_("_Change the background") if self.here and self.old else
                            _("_Add to the picture") if self.here else _("_Create"))

    # ---- The preview ------------------------------------------------------------

    def _changed(self):
        if not self.redraw_id:
            self.redraw_id = GLib.idle_add(self._redraw)

    def _wanted(self):
        """The settings as they are used: a new page always has its color"""
        return dict(self.settings, fill=self.settings['fill'] or not self.here)

    def _redraw(self):
        self.redraw_id = 0
        width, height = self.page[:2]
        room = self.preview.get_allocation()
        scale = min(max(50, room.width - 8) / width, max(50, room.height - 8) / height)
        marks = background_art.arrange(self.data, width, height, self._wanted())
        self.shown = design_builder.svg_pixbuf(marks, width, height, scale)
        self.under = None
        if self.here and not self.settings['fill']:
            self.under = self.image.get_thumbnail(min(1024, self.shown.get_width()), min(1024, self.shown.get_height()),
                                                  Gimp.PixbufTransparency.KEEP_ALPHA)
        self.preview.queue_draw()
        return False

    def _draw(self, area, cr):
        if not self.shown:
            return
        w, h = self.shown.get_width(), self.shown.get_height()
        cr.translate((area.get_allocated_width() - w) / 2, (area.get_allocated_height() - h) / 2)
        if self.under:
            cr.save()
            cr.scale(w / self.under.get_width(), h / self.under.get_height())
            self.Gdk.cairo_set_source_pixbuf(cr, self.under, 0, 0)
            cr.paint()
            cr.restore()
        self.Gdk.cairo_set_source_pixbuf(cr, self.shown, 0, 0)
        cr.paint()

    # ---- What it does -------------------------------------------------------------

    def _save(self):
        Gtk = self.Gtk
        dialog = Gtk.Dialog(title=_("Keep my version"), transient_for=self.window, modal=True)
        dialog.add_button(_("_Cancel"), Gtk.ResponseType.CANCEL)
        dialog.add_button(_("_Save"), Gtk.ResponseType.OK)
        dialog.set_default_response(Gtk.ResponseType.OK)
        area = dialog.get_content_area()
        area.set_spacing(8)
        area.set_border_width(12)
        area.add(self._label(_("Give it a name. It will be here the next time, with your colors and sliders.")))
        entry = Gtk.Entry(text=design_builder.background_name(self.data), activates_default=True)
        area.add(entry)
        area.add(self._label(_("It is a JSON file in %s that you can also share or edit.") % own_folder(), 'create-dim'))
        dialog.show_all()
        answer, name = dialog.run(), entry.get_text().strip()
        dialog.destroy()
        if answer != Gtk.ResponseType.OK or not name:
            return
        try:
            path = save_own(name, self.data, self.settings)
        except (OSError, background_art.BackgroundError) as error:
            self.note.set_text(str(error))
            return
        self.all = background_art.load([own_folder()])
        ident = os.path.basename(path)[:-5]
        self.data = next((data for data in self.all if data['id'] == ident), self.data)
        self._fill_cards()
        self.note.set_text(_("Saved as “%s”.") % name)

    def _create(self):
        self.note.set_text(_("Drawing the layers…"))
        self.main.set_sensitive(False)
        self.window.get_window().set_cursor(self.Gdk.Cursor.new_from_name(self.window.get_display(), 'progress'))
        GLib.timeout_add(60, self._really_create)

    def _really_create(self):
        try:
            if self.here:
                if self.image.get_base_type() == Gimp.ImageBaseType.INDEXED:
                    raise RuntimeError(_("This picture can only have a few colors. Choose Image > Mode > RGB first."))
                old = self.old if self.old and self.old.is_valid() else None
                put(self.image, self.data, self._wanted(), old)
            else:
                Gimp.Display.new(new_image(self.data, self.settings, *self.page))
            Gimp.displays_flush()
        except (GLib.Error, RuntimeError, TypeError) as error:
            self.note.set_text(str(error))
            self.main.set_sensitive(True)
            self.window.get_window().set_cursor(None)
            return False
        self.window.destroy()
        return False


def _run(procedure, run_mode, image, _drawables, _config, _data):
    if run_mode != Gimp.RunMode.INTERACTIVE:
        return procedure.new_return_values(Gimp.PDBStatusType.CALLING_ERROR,
                                           GLib.Error('This procedure only works interactively.'))
    Window(image).Gtk.main()
    return procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())


def create_procedure(plug_in):
    procedure = Gimp.ImageProcedure.new(plug_in, PROC_NAME, Gimp.PDBProcType.PLUGIN, _run, None)
    procedure.set_sensitivity_mask(Gimp.ProcedureSensitivityMask.ALWAYS)
    procedure.set_documentation(_("Snow, a village, flowers or shapes that fit every page, with sliders for what is on them"),
                                _("Backgrounds are JSON files. Your own can be put in the folder “backgrounds” of your profile."),
                                PROC_NAME)
    procedure.set_menu_label(_("_Backgrounds..."))
    procedure.set_attribution('GIMPCraft', 'GIMPCraft', '2026')
    procedure.add_menu_path('<Image>/File/Create')
    procedure.add_menu_path('<Image>/Layer')
    return procedure
