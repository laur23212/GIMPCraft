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

"""The window "Storage": how much room GIMPCraft takes, and what of it can go. Templates can be got again from GitHub.

exports: Window, create_procedures
used_by: local-ai.py; templates.py opens it over its own window. app/widgets/gimpdesigns.c calls GET_PROC_NAME
related: storage.py counts and deletes, template_store.py has the files of the templates
rules:   what takes long runs in a thread, and only the main loop touches the window. Nothing is deleted with one click:
         the button asks to be pressed again.
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | storage | created
"""

import os
import shutil
import threading

import gi
gi.require_version('Gimp', '3.0')
from gi.repository import Gimp, Gio, GLib, GObject

import ready_designs
import storage
import template_store
import window_parts

def N_(message): return message
def _(message): return GLib.dgettext(None, message)

PROC_NAME = 'python-fu-storage'
GET_PROC_NAME = 'python-fu-get-templates'
CONFIRM_SECONDS = 4
CARDS_AT_ONCE = 24          # then the window answers again


def places():
    return storage.Places(Gimp.directory(), GLib.get_user_data_dir(), GLib.get_user_cache_dir())


def program():
    """The AppImage is one file. A Flatpak is counted by Flatpak, and elsewhere it shares its folder with others"""
    path = os.environ.get('APPIMAGE')
    if path and os.path.isfile(path):
        return path
    return Gimp.installation_directory() if os.name == 'nt' else None


def size_text(size):
    if size >= 1e9:
        return _("%.1f GB") % (size / 1e9)
    if size >= 1e6:
        return _("%d MB") % round(size / 1e6)
    return _("%d kB") % -(-size // 1000)


class Window(window_parts.Parts):
    """over: the window it was opened from. Then it does not end the plug-in, and run() returns when it is closed"""

    def __init__(self, over=None, show_templates=False):
        super().__init__(PROC_NAME)
        Gtk = self.Gtk
        self.store, self.items, self.counting, self.again = ready_designs.store(), [], False, False
        self.working, self.stop, self.alive, self.asked = False, False, True, None
        self.chosen, self.kind, self.category, self.here, self.filled = set(), '', '', True, 0
        self.window = self._new_window(_("Storage"), PROC_NAME, 860, 720, over)
        self.window.connect('destroy', lambda _window: self._closed())
        self.pages = Gtk.Stack(transition_type=Gtk.StackTransitionType.SLIDE_LEFT_RIGHT)
        self.window.add(self.pages)
        self.pages.add_named(self._make_overview(), 'overview')
        self.pages.add_named(self._make_templates(), 'templates')
        self.pages.show_all()
        self.free.hide()
        self.progress.hide()
        self.stop_button.hide()
        self._count()
        if show_templates:
            self._show_templates()
        self.window.show()

    def _closed(self):
        self.alive, self.stop = False, True

    def _later(self, action, *args):
        """From a thread: in the main loop, if the window is still there"""
        GLib.idle_add(lambda: bool(self.alive and action(*args)) and False)

    def _sure(self, button, action):
        """The first click asks, the second one does it"""
        if self.asked == button:
            self._forget()
            action()
            return
        self._forget()
        self.asked, self.asked_text = button, button.get_label()
        button.set_label(_("Press again to delete"))
        button.get_style_context().add_class('destructive-action')
        self.asked_id = GLib.timeout_add_seconds(CONFIRM_SECONDS, lambda: self._forget())
        button.connect('destroy', lambda gone: self._forget() if self.asked == gone else None)

    def _forget(self):
        button, self.asked = self.asked, None
        if button:
            GLib.source_remove(self.asked_id)
            button.set_label(self.asked_text)
            button.get_style_context().remove_class('destructive-action')
        return False

    # ---- All that there is --------------------------------------------------

    def _make_overview(self):
        Gtk = self.Gtk
        whole = self._box(spacing=12, margin=18)
        line = self._box(False, 12)
        self.total = self._label(_("Counting…"), 'create-title', False)
        line.pack_start(self.total, True, True, 0)
        line.pack_start(self._button(_("_Count again"), self._count, valign=Gtk.Align.CENTER), False, False, 0)
        whole.pack_start(line, False, False, 0)
        whole.pack_start(self._label(_("Used by GIMPCraft on this computer. Your own photos and designs are not counted."),
                                     'create-dim'), False, False, 0)
        self.bar = Gtk.DrawingArea(height_request=18)
        self.bar.connect('draw', self._draw_bar)
        whole.pack_start(self.bar, False, False, 0)
        self.kinds_box = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=5, min_children_per_line=2)
        whole.pack_start(self.kinds_box, False, False, 0)
        self.free = self._label('', 'create-dim')
        whole.pack_start(self.free, False, False, 0)
        self.rows = self._box(spacing=0)
        scrolled = self._scrolled(self.rows)
        scrolled.set_min_content_height(190)    # with large letters on a small screen nothing was left for it
        whole.pack_start(scrolled, True, True, 0)
        line = self._box(False, 8)
        line.pack_end(self._button(_("_Close"), self.window.close), False, False, 0)
        whole.pack_start(line, False, False, 0)
        return whole

    def _count(self):
        if self.counting:                       # something changed in the meantime
            self.again = True
            return
        self.counting = True
        where, what = places(), program()

        def work():
            items = storage.look(where, what)
            self._later(self._counted, items)
        threading.Thread(target=work, daemon=True).start()

    def _counted(self, items):
        self.counting = False
        if self.again:
            self.again = False
            self._count()
            return
        self.items = items
        self.total.set_text(size_text(sum(item.bytes for item in items)))
        try:
            space = shutil.disk_usage(os.path.expanduser('~')).free
            self.free.set_text(_("%s are free on this computer.") % size_text(space))
            self.free.show()
        except OSError:
            pass
        kinds = [(id_, name, color) for id_, name, color in storage.KINDS if any(item.kind == id_ for item in items)]
        if self.kind not in [kind[0] for kind in kinds]:
            self.kind = ''
        for child in self.kinds_box.get_children():
            child.destroy()
        self.filling = True
        self._choices([('', N_("Everything"), None)] + kinds, self._kind_line, self.kind, self._choose_kind, self.kinds_box)
        self.filling = False
        self.kinds_box.show_all()
        self._fill_rows()
        self.bar.queue_draw()

    def _kind_line(self, kind):
        line = self._box(False, 8)
        if kind[2]:
            line.pack_start(self._dot(kind[2]), False, False, 0)
        size = sum(item.bytes for item in self.items if item.kind == kind[0] or not kind[0])
        line.pack_start(self._label('%s · %s' % (_(kind[1]), size_text(size)), wrap=False), False, False, 0)
        return line

    def _dot(self, color, height=6):
        area = self.Gtk.DrawingArea(width_request=14 if height == 6 else 5, height_request=height, valign=self.Gtk.Align.CENTER)

        def draw(widget, cr):
            cr.set_source_rgb(*[int(color[i:i + 2], 16) / 255 for i in (1, 3, 5)])
            cr.rectangle(0, 0, widget.get_allocated_width(), widget.get_allocated_height())
            cr.fill()
        area.connect('draw', draw)
        return area

    def _draw_bar(self, area, cr):
        """One part for each kind, as wide as its share"""
        width, height = area.get_allocated_width(), area.get_allocated_height()
        whole, x = sum(item.bytes for item in self.items), 0
        if not whole:
            return
        for id_, _name, color in storage.KINDS:
            size = sum(item.bytes for item in self.items if item.kind == id_)
            if size:
                part = max(3, width * size / whole)
                cr.set_source_rgba(*[int(color[i:i + 2], 16) / 255 for i in (1, 3, 5)], 1 if self.kind in ('', id_) else 0.3)
                cr.rectangle(x, 0, max(2, part - 1), height)
                cr.fill()
                x += part

    def _choose_kind(self, kind):
        self.kind = kind
        self._fill_rows()
        self.bar.queue_draw()

    def _fill_rows(self):
        for child in self.rows.get_children():
            child.destroy()
        colors = {id_: color for id_, _name, color in storage.KINDS}
        shown = [item for item in self.items if item.kind == self.kind or not self.kind]
        if not any(item.id == 'templates' for item in self.items) and self.kind in ('', 'templates'):
            shown.append(storage.Item('templates', 'templates', N_("Templates"), N_("Choose which ones to keep"), 0, '', [], False))
        for item in sorted(shown, key=lambda item: (item.id != 'templates', -item.bytes)):
            row = self._box(False, 12, margin_top=10, margin_bottom=10, margin_end=8)
            row.pack_start(self._dot(colors[item.kind], 36), False, False, 0)
            texts = self._box(spacing=2)
            texts.pack_start(self._label(_(item.name), 'create-heading', False), False, False, 0)
            texts.pack_start(self._label(_(item.detail), 'create-dim'), False, False, 0)
            row.pack_start(texts, True, True, 0)
            row.pack_start(self._label(size_text(item.bytes), wrap=False), False, False, 0)
            if item.folder and os.path.isdir(item.folder):
                button = self.Gtk.Button.new_from_icon_name('folder-open-symbolic', self.Gtk.IconSize.BUTTON)
                button.set_valign(self.Gtk.Align.CENTER)
                button.set_tooltip_text(_("Open this folder"))
                button.connect('clicked', lambda _button, folder=item.folder: self._open_folder(folder))
                row.pack_start(button, False, False, 0)
            if item.id == 'templates':
                row.pack_start(self._button(_("C_hoose…"), self._show_templates, True, valign=self.Gtk.Align.CENTER), False, False, 0)
            elif item.removable:
                button = self.Gtk.Button(label=_("Clear") if item.kind == 'cache' else _("Delete"), valign=self.Gtk.Align.CENTER)
                button.connect('clicked', lambda widget, what=item: self._sure(widget, lambda: self._remove(what)))
                row.pack_start(button, False, False, 0)
            self.rows.pack_start(row, False, False, 0)
            self.rows.pack_start(self.Gtk.Separator(), False, False, 0)
        self.rows.show_all()

    def _open_folder(self, folder):
        try:
            window_parts.open_address(Gio.File.new_for_path(folder).get_uri())
        except GLib.Error as error:
            self._say(error.message)

    def _remove(self, item):
        try:
            storage.remove(places(), item)
        except OSError as error:
            self._say(_("It could not be deleted, maybe it is in use: %s") % error)
        self._count()

    def _say(self, text):
        message = self.Gtk.MessageDialog(transient_for=self.window, modal=True, text=text)
        message.add_button(_("_Close"), self.Gtk.ResponseType.CLOSE)
        message.run()
        message.destroy()

    # ---- The templates ------------------------------------------------------

    def _make_templates(self):
        Gtk = self.Gtk
        whole = self._box(spacing=10, margin=18)
        line = self._box(False, 12)
        line.pack_start(self._button(_("_Back"), self._back), False, False, 0)
        line.pack_start(self._label(_("Templates"), 'create-title', False), False, False, 0)
        both, self.sides = self._choices((('here', N_("Your templates")), ('online', N_("Get from GitHub"))),
                                         lambda entry: self._label(_(entry[1]), wrap=False), 'here', self._choose_side)
        line.pack_end(both, False, False, 0)
        whole.pack_start(line, False, False, 0)
        self.about = self._label('', 'create-dim')
        whole.pack_start(self.about, False, False, 0)
        self.categories = Gtk.ComboBoxText()
        self.categories.connect('changed', lambda combo: None if self.filling else self._choose_category(combo.get_active_id()))
        line = self._box(False, 8)
        line.pack_start(self._label(_("Category"), wrap=False), False, False, 0)
        line.pack_start(self.categories, False, False, 0)
        self.all_button = Gtk.Button()
        self.all_button.connect('clicked', lambda _button: self._choose_all())
        line.pack_start(self.all_button, False, False, 0)
        whole.pack_start(line, False, False, 0)
        self.cards = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=8, min_children_per_line=3,
                                 homogeneous=True, valign=Gtk.Align.START)
        place = self._box(spacing=8)
        self.nothing = self._label('', 'create-dim', margin=20)
        place.pack_start(self.nothing, False, False, 0)
        place.pack_start(self.cards, False, False, 0)
        whole.pack_start(self._scrolled(place), True, True, 0)
        self.progress = Gtk.ProgressBar()
        whole.pack_start(self.progress, False, False, 0)
        line = self._box(False, 8)
        self.sum = self._label('', wrap=False)
        line.pack_start(self.sum, True, True, 0)
        self.stop_button = self._button(_("_Stop"), self._stop)
        line.pack_start(self.stop_button, False, False, 0)
        line.pack_start(self._button(_("_Close"), self.window.close), False, False, 0)
        self.act = Gtk.Button()
        self.act.connect('clicked', lambda button: self._sure(button, self._delete) if self.here else self._get())
        line.pack_start(self.act, False, False, 0)
        whole.pack_start(line, False, False, 0)
        return whole

    def _show_templates(self):
        self.pages.set_visible_child_name('templates')
        self._read()

    def _back(self):
        self.pages.set_visible_child_name('overview')
        self._count()

    def _stop(self):
        self.stop = True

    def _choose_side(self, side):
        self.here, self.category = side == 'here', ''
        self._read()

    def _read(self):
        """Which ones are on this side, in the order of the window of the templates. One that was never used can be on
        both: it is shown everywhere, but not downloaded yet"""
        self._forget()
        deleted = self.store.deleted()
        self.entries = [entry for entry in ready_designs.known(self.store)
                        if (entry[0] not in deleted if self.here else not self.store.is_here(entry[0]))]
        self.chosen = set()
        names = dict(ready_designs.categories())
        count = {}
        for entry in self.entries:
            count[entry[3]] = count.get(entry[3], 0) + 1
        self.filling = True
        self.categories.remove_all()
        self.categories.append('', '%s (%d)' % (_("Everything"), len(self.entries)))
        for id_, name in names.items():
            if id_ in count:
                self.categories.append(id_, '%s (%d)' % (_(name), count[id_]))
        if self.category not in count:
            self.category = ''
        self.categories.set_active_id(self.category)
        self.filling = False
        self.about.set_text(
            _("Delete what you do not need, its files are really gone then. You can get it again from GitHub at any time.")
            if self.here else
            _("These templates are not on this computer. Choose what you want: one is there after about a second."))
        self.nothing.set_text(_("You have deleted all templates.") if self.here else
                              _("You have all templates."))
        self.nothing.set_visible(not self.entries)
        self._fill_cards()

    def _choose_category(self, category):
        self.category, self.chosen = category or '', set()
        self._fill_cards()

    def _shown(self):
        return [entry for entry in self.entries if entry[3] == self.category or not self.category]

    def _fill_cards(self):
        for child in self.cards.get_children():
            child.destroy()
        self.checks, self.filled = {}, self.filled + 1
        left, turn = self._shown(), self.filled

        def some():
            if not self.alive or turn != self.filled:
                return False
            for entry in left[:CARDS_AT_ONCE]:
                self.cards.add(self._card(entry))
            del left[:CARDS_AT_ONCE]
            self.cards.show_all()
            return bool(left)
        if some():
            GLib.idle_add(some)
        self._update()

    def _card(self, entry):
        button = self.Gtk.ToggleButton(relief=self.Gtk.ReliefStyle.NONE, active=entry[0] in self.chosen)
        button.get_style_context().add_class('create-choice')
        box = self._box(spacing=4)
        pixbuf = ready_designs.picture(entry, window_parts.CARD, window_parts.CARD)
        picture = (self.Gtk.Image.new_from_pixbuf(pixbuf) if pixbuf else
                   self.Gtk.Image.new_from_icon_name('image-x-generic', self.Gtk.IconSize.DIALOG))
        picture.set_size_request(-1, window_parts.CARD)
        box.pack_start(picture, False, False, 0)
        box.pack_start(self._label(_(entry[1]), wrap=False, xalign=0.5, ellipsize=3, max_width_chars=18), False, False, 0)
        size = self.store.used(entry[0]) if self.here else self.store.size(entry[0])
        box.pack_start(self._label(size_text(size) if size else _("Not downloaded yet"), 'create-dim', False, xalign=0.5),
                       False, False, 0)
        button.add(box)
        button.get_accessible().set_name(_(entry[1]))
        button.connect('toggled', lambda widget, name=entry[0]: self._toggled(name, widget.get_active()))
        self.checks[entry[0]] = button
        return button

    def _toggled(self, name, active):
        (self.chosen.add if active else self.chosen.discard)(name)
        if not self.filling:
            self._update()

    def _choose_all(self):
        names = {entry[0] for entry in self._shown()}
        self.chosen = set() if self.chosen == names else names
        self.filling = True
        for name, button in self.checks.items():
            button.set_active(name in self.chosen)
        self.filling = False
        self._update()

    def _update(self):
        self._forget()
        names = {entry[0] for entry in self._shown()}
        self.all_button.set_label(_("Choose none") if names and self.chosen == names else
                                  _("Choose the whole category") if self.category else _("Choose all"))
        for widget in (self.all_button, self.categories):
            widget.set_sensitive(bool(self.entries) and not self.working)
        for widget in self.sides.values():
            widget.set_sensitive(not self.working)
        self.cards.set_sensitive(not self.working)
        size = sum((self.store.used if self.here else self.store.size)(name) for name in self.chosen)
        self.sum.set_text('%s: %d · %s' % (_("Chosen"), len(self.chosen), size_text(size)) if self.chosen else '')
        self.act.set_label(_("Delete") if self.here else _("Download"))
        self.act.set_sensitive(bool(self.chosen) and not self.working)
        style = self.act.get_style_context()
        (style.remove_class if self.here else style.add_class)('suggested-action')

    def _delete(self):
        self.store.delete(self.chosen)
        kept = any(self.store.used(name) for name in self.chosen)
        self._read()
        if kept:
            self._say(_("They are hidden now. Their files are a part of the program that can not be changed."))

    def _get(self):
        names, self.stop, self.working = sorted(self.chosen), False, True
        self.progress.set_fraction(0)
        self.progress.show()
        self.stop_button.show()
        self._update()

        def work():
            problem = None
            try:
                self.store.get(names, lambda done, whole: self._later(self.progress.set_fraction, done / whole), lambda: self.stop)
            except template_store.Stopped:
                pass
            except OSError as error:
                problem = error
            self._later(self._got, problem)
        threading.Thread(target=work, daemon=True).start()

    def _got(self, problem):
        self.working = False
        self.progress.hide()
        self.stop_button.hide()
        self._read()
        if problem:
            self._say(_("The download did not work. Is there internet?\n\n%s") % problem)


def _run(procedure, config, _data):
    if config.get_property('run-mode') != Gimp.RunMode.INTERACTIVE:
        return procedure.new_return_values(Gimp.PDBStatusType.CALLING_ERROR,
                                           GLib.Error('This procedure only works interactively.'))
    window = Window()
    window.Gtk.main()
    return procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())


def _run_get(procedure, config, _data):
    """For the C part, when somebody uses a template that is not there yet"""
    try:
        ready_designs.store().get((config.get_property('names') or '').split())
    except (OSError, template_store.Stopped) as error:
        return procedure.new_return_values(Gimp.PDBStatusType.EXECUTION_ERROR, GLib.Error(
            _("This template is downloaded when it is used for the first time, and that did not work. "
              "Is there internet?\n\n%s") % error))
    return procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())


def create_procedures():
    return {PROC_NAME: _create, GET_PROC_NAME: _create_get}


def _create(plug_in):
    procedure = Gimp.Procedure.new(plug_in, PROC_NAME, Gimp.PDBProcType.PLUGIN, _run, None)
    procedure.set_sensitivity_mask(Gimp.ProcedureSensitivityMask.ALWAYS)
    procedure.set_documentation(_("See how much room GIMPCraft takes, and delete what you do not need"),
                                _("Templates that were deleted can be downloaded again."), PROC_NAME)
    procedure.set_menu_label(_("_Storage..."))
    procedure.set_attribution('GIMPCraft', 'GIMPCraft', '2027')
    procedure.add_menu_path('<Image>/Edit')
    procedure.add_enum_argument('run-mode', 'Run mode', 'The run mode', Gimp.RunMode, Gimp.RunMode.INTERACTIVE,
                                GObject.ParamFlags.READWRITE)
    return procedure


def _create_get(plug_in):
    procedure = Gimp.Procedure.new(plug_in, GET_PROC_NAME, Gimp.PDBProcType.PLUGIN, _run_get, None)
    procedure.set_sensitivity_mask(Gimp.ProcedureSensitivityMask.ALWAYS)
    procedure.set_documentation('Download templates of GIMPCraft', 'Those that are there already are not downloaded again.',
                                GET_PROC_NAME)
    procedure.set_attribution('GIMPCraft', 'GIMPCraft', '2027')
    procedure.add_string_argument('names', 'Names', 'As in catalogue.json, with spaces between them', '',
                                  GObject.ParamFlags.READWRITE)
    return procedure
