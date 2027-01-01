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

"""Templates: choose one, and change its words and pictures by hand. Works without any AI.

exports: PROC_NAME, create_procedure, Window, SAMPLES, sample
used_by: local-ai.py, test-easy-edit.py
rules:   the same layouts as in "Create with AI", with sample words, and the finished files of ready_designs.py.
         This is the only window with templates: a second one with the same name only confuses.
         Easy Edit opens with the design.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import os

import gi
gi.require_version('Gimp', '3.0')
from gi.repository import Gimp, GLib, GObject

import design_again
import design_builder
import design_jobs
import design_layouts as dl
import design_occasions as occasions
import easy_edit
import ready_designs
import storage_window
import window_parts

def N_(message): return message
def _(message): return GLib.dgettext(None, message)

PROC_NAME = 'python-fu-templates'
FIELDS = ('kicker', 'title', 'subtitle', 'when', 'where', 'details')
SAMPLES = {
    'book': (N_("Book launch"), N_("Title of the book"), N_("A novel by the author"), N_("Friday, March 12, 6:30 pm"),
             N_("City library, reading room"), N_("Guest: name of the guest\nFree entry")),
    'conference': (N_("Conference"), N_("Cities for people"), N_("Architecture, transport and green places"),
                   N_("October 14 – 16"), N_("Palace of Culture"), N_("Register until September 1\nFree entry for students")),
    'university': (N_("Conference"), N_("Faith and science in dialogue"), N_("Theology and physics at the same table"),
                   N_("May 20 – 22"), N_("Faculty of Physics, main building"), N_("Free entry\nSign up until May 10")),
    'concert': (N_("Concert"), N_("Summer night"), N_("Name of the band and guests"), N_("Saturday, July 10, 8 pm"),
                N_("Open-air theatre"), N_("Tickets: 40\nChildren enter for free")),
    'exhibition': (N_("Exhibition"), N_("Evening light"), N_("Paintings and photographs"), N_("May 7 – June 20"),
                   N_("Museum of Art, room 3"), N_("Tuesday – Sunday, 10 am – 6 pm\nFree entry")),
    'church': (N_("Patronal feast"), N_("Saint Nicholas"), N_("We look forward to praying with you"), N_("Monday, December 6"),
               N_("Saint Nicholas Church"), N_("8:00 Matins\n9:30 Divine Liturgy\n12:00 Agape meal")),
    'community': (N_("Fair"), N_("Spring fair"), N_("Honey, flowers and pottery"), N_("April 17 and 18, 10 am – 6 pm"),
                  N_("In the churchyard"), N_("40 craftsmen\nA playground for children")),
    'shop': (N_("New"), N_("The corner bakery"), N_("Bread, pies and coffee"), N_("Every day, 7 am – 7 pm"),
             N_("12 Main Street"), N_("Apple pie – 10\nWalnut cake – 12\nCoffee – 8")),
    'party': (N_("Invitation"), N_("Maria and Andrew"), N_("We would love to celebrate with you"), N_("Sunday, September 5, 2 pm"),
              N_("Holy Trinity Church"), N_("Dinner: Garden House, 5 pm\nPlease reply until August 1")),
    'greeting': (N_("With love"), N_("Happy holidays"), N_("Health, joy and peace in your home"), '', '', N_("The Marin family")),
}
PREVIEW = 760


def sample(layout, lucky='', people=0, parts=0):
    """The words that show what goes where. lucky: the occasion that was chosen.
    people, parts: how many persons, and days or places, the design begins with"""
    fits = [entry[0] for entry in occasions.OCCASIONS if layout in entry[2]]
    fits.sort(key=lambda name: name != 'university')            # its words fit what was made for it best
    name = lucky if lucky in fits else fits[0] if fits else 'conference'
    words = {field: _(text) if text else '' for field, text in zip(FIELDS, SAMPLES[name])}
    own = {'willow': (N_("Palm Sunday"), N_("Blessed is He who comes")), 'blossom': (N_("Christ is risen!"), None),
           'eggs': (N_("Christ is risen!"), None), 'nativity': (N_("Christ is born!"), None),
           'village': (N_("Merry Christmas"), None), 'snowfall': (N_("Merry Christmas"), None),
           'star': (N_("Merry Christmas"), None), 'orchard': (N_("Christ is risen!"), None)}.get(layout)
    if own and (name == 'greeting' or layout == 'willow'):
        words['title'] = _(own[0])
        if own[1]:
            words['subtitle'] = _(own[1])
    if layout == 'willow':
        words['kicker'] = ''
    if people:
        words['people'] = [design_again.person() for _number in range(people)]
    if parts:
        words['plan'] = [design_again.part(number) for number in range(parts)]
    return words


class Window(window_parts.Parts):
    def __init__(self):
        super().__init__(PROC_NAME)
        Gtk = self.Gtk
        self.opened, self.redraw_id, self.occasion = None, 0, ''
        self.ready = {entry[0]: entry for entry in ready_designs.ready() + ready_designs.own()}
        self.layout = next(iter(self.ready), 'brush')
        kinds_of = ((('', N_("Everything")),) + occasions.OCCASIONS + ready_designs.KINDS +
                    ((ready_designs.OWN, N_("My templates")),))
        self.format, self.palette = dl.FORMATS[0][0], None
        self.window = self._new_window(_("Templates"), PROC_NAME, 1080, 760)
        self.window.connect('destroy', lambda _window: GLib.source_remove(self.redraw_id) if self.redraw_id else None)
        whole = self._box(spacing=10, margin=14)
        self.window.add(whole)
        # without a minimum the window gets as high as if they were in one column, higher than most screens
        kinds = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=10, min_children_per_line=4)
        self.search = Gtk.SearchEntry(placeholder_text=_("Search, for example: birthday, poster, menu"))
        self.search.connect('search-changed', lambda _entry: self._searched())
        self.search.connect('stop-search', lambda entry: entry.set_text('') if entry.get_text() else self.window.close())
        whole.pack_start(self.search, False, False, 0)
        # typing searches, wherever the keyboard is; Space and Enter stay with the buttons
        self.window.connect('key-press-event', lambda _window, event:
                            not self.search.has_focus() and event.keyval != self.Gdk.KEY_space
                            and self._typed(event))
        _box, self.kinds = self._choices(kinds_of, lambda entry: self._label(_(entry[1]), wrap=False), '',
                                         self._choose_occasion, kinds)
        self.kind_names = {entry[0]: _(entry[1]) for entry in kinds_of}
        self.kinds_fold = self._folding(kinds)
        whole.pack_start(self.kinds_fold, False, False, 0)
        self.own_line = self._own_line()
        whole.pack_start(self.own_line, False, False, 0)

        columns = self._box(False, 14)
        whole.pack_start(columns, True, True, 0)
        self.cards = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=8, min_children_per_line=3,
                                 homogeneous=True, valign=Gtk.Align.START)
        place = self._box(spacing=8)
        self.nothing = self._label('', 'create-dim', margin=20)
        place.pack_start(self.nothing, False, False, 0)
        place.pack_start(self.cards, False, False, 0)
        columns.pack_start(self._scrolled(place), True, True, 0)
        side = self._box(spacing=8, width_request=360)
        columns.pack_start(side, False, False, 0)
        self.picture = Gtk.Image(vexpand=True)
        side.pack_start(self.picture, True, True, 0)
        self.format_label = self._label('', 'create-dim', False, xalign=0.5)
        side.pack_start(self.format_label, False, False, 0)
        self.looks = self._box(spacing=8)               # only for those that are drawn when they open
        side.pack_start(self.looks, False, False, 0)
        line = self._box(False, 8)
        line.pack_start(self._label(_("Size"), wrap=False), False, False, 0)
        sizes = Gtk.ComboBoxText()
        for entry in dl.FORMATS:
            sizes.append(entry[0], _(entry[1]))
        sizes.set_active_id(self.format)
        sizes.connect('changed', lambda combo: self._set('format', combo.get_active_id()))
        line.pack_start(sizes, True, True, 0)
        self.looks.pack_start(line, False, False, 0)
        self.numbers = {}                               # how many people and days: more can be added later
        line = self._box(False, 16)
        for name in ('pictures', 'parts'):
            both, label = self._box(False, 6), self._label('', wrap=False)
            spin = Gtk.SpinButton.new_with_range(0, 9, 1)
            spin.connect('value-changed', lambda _spin: None if self.filling else self._changed())
            both.pack_start(label, False, False, 0)
            both.pack_start(spin, False, False, 0)
            line.pack_start(both, False, False, 0)
            self.numbers[name] = both, label, spin
        self.looks.pack_start(line, False, False, 0)
        self.looks.pack_start(self._label(_("Colors"), wrap=False), False, False, 0)
        self.swatches = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=10)
        self.looks.pack_start(self.swatches, False, False, 0)

        line = self._box(False, 8)
        line.pack_start(self._button(_("_Storage…"), self._storage, tooltip_text=_("Delete templates, or get them again")),
                        False, False, 0)
        self.drop = self._button(_("_Delete…"), self._delete, tooltip_text=_("Delete the chosen template from this computer"))
        line.pack_start(self.drop, False, False, 0)
        line.pack_start(self._label(_("You change the words, pictures and colors in the next step."), 'create-dim'), True, True, 0)
        line.pack_start(self._button(_("_Close"), self.window.destroy), False, False, 0)
        self.main = self._button(_("_Use this template"), self._open, True)
        line.pack_start(self.main, False, False, 0)
        whole.pack_start(line, False, False, 0)
        self._fill_cards()
        self._fill_swatches()
        whole.show_all()
        self.nothing.hide()
        self._show_parts()
        self._set_numbers()
        self.main.grab_focus()                          # else the search does not say what it is for
        self.window.show()
        self._changed()

    # ---- The categories -----------------------------------------------------

    def _folding(self, kinds):
        """The categories can be folded away, which leaves more room for the templates. The title says which one is
        chosen, also when they are hidden. The next window begins as this one was left."""
        remember = os.path.join(Gimp.directory(), 'local-ai', 'templates-categories.txt')
        try:
            with open(remember, encoding='utf-8') as file:
                hidden = file.read().strip() == 'hidden'
        except (OSError, UnicodeDecodeError):
            hidden = False

        def folded(fold, _property):
            try:
                os.makedirs(os.path.dirname(remember), exist_ok=True)
                with open(remember, 'w', encoding='utf-8') as file:
                    file.write('shown' if fold.get_expanded() else 'hidden')
            except OSError:
                pass                                    # then the next window shows them
            if not fold.get_expanded():
                GLib.idle_add(self._back_on_screen)     # when it is known how much room they leave

        fold = self.Gtk.Expander(label=_("Category: %s") % self.kind_names[self.occasion], expanded=not hidden, spacing=6)
        fold.add(kinds)
        fold.connect('notify::expanded', folded)
        return fold

    def _back_on_screen(self):
        """The categories can make the window higher than the screen, and GTK never makes it lower again by itself"""
        inside = self.window.get_window()
        if inside and not self.window.is_maximized():
            area = self.window.get_display().get_monitor_at_window(inside).get_workarea()
            width, height = self.window.get_size()
            if inside.get_frame_extents().y + inside.get_frame_extents().height > area.y + area.height:
                self.window.resize(width, min(height, self.window.get_default_size()[1]))
        return False

    def _choose_occasion(self, name):
        self.occasion = name
        if self.search.get_text():
            self.search.set_text('')                    # this also fills the cards, a little later
        self._fill_cards()

    def _typed(self, event):
        """The first letter goes on in the search, or a space would press the button that has the keyboard"""
        taken = self.search.handle_event(event)
        if taken and self.search.get_text():
            self.search.grab_focus_without_selecting()
        return taken

    def _searched(self):
        """It looks everywhere, so no occasion is chosen any more"""
        if self.search.get_text() and self.occasion:
            self.occasion, self.filling = '', True
            self.kinds[''].set_active(True)
            self.filling = False
        self._fill_cards()

    # ---- The own ones -------------------------------------------------------

    def _own_line(self):
        Gtk = self.Gtk
        line = self._box(False, 8)
        line.pack_start(self._button(_("_Add a PSD or XCF file…"), self._add), False, False, 0)
        more = Gtk.MenuButton(label=_("Find more online"))
        popover, inside = Gtk.Popover.new(more), self._box(spacing=2, margin=12)
        inside.pack_start(self._label(_("Download a PSD file there, then add it here. Each website has its own license, "
                                        "so check what it allows.")), False, False, 4)
        for name, address in ready_designs.WEBSITES:
            inside.pack_start(Gtk.LinkButton.new_with_label(address, name), False, False, 0)
        inside.show_all()
        popover.add(inside)
        more.set_popover(popover)
        line.pack_start(more, False, False, 0)
        return line

    def _add(self):
        Gtk = self.Gtk
        dialog = Gtk.FileChooserNative.new(_("Add a template"), self.window, Gtk.FileChooserAction.OPEN, None, None)
        files = Gtk.FileFilter()
        files.set_name(_("Templates (PSD, XCF)"))
        for ending in ('psd', 'PSD', 'psb', 'PSB', 'xcf', 'XCF'):
            files.add_pattern('*.' + ending)
        dialog.add_filter(files)
        path = dialog.get_filename() if dialog.run() == Gtk.ResponseType.ACCEPT else None
        dialog.destroy()
        if path:
            self._busy(True)
            try:
                self._read_own(ready_designs.add_own(path))
            except (GLib.Error, OSError) as error:
                self._say(str(error))
            self._busy(False)

    def _delete(self):
        Gtk = self.Gtk
        entry = self.ready[self.layout]
        own = entry[3] == ready_designs.OWN
        ask = Gtk.MessageDialog(transient_for=self.window, modal=True, message_type=Gtk.MessageType.QUESTION,
                                text=_("Delete the template \"%s\"?") % (entry[1] if own else _(entry[1])),
                                secondary_text=_("It cannot be brought back.") if own else
                                _("You can get it again from GitHub, under Storage."))
        ask.add_button(_("_Cancel"), Gtk.ResponseType.CANCEL)
        ask.add_button(_("_Delete"), Gtk.ResponseType.OK)
        answer = ask.run()
        ask.destroy()
        if answer == Gtk.ResponseType.OK:
            if own:
                ready_designs.delete_own(entry)
            else:
                ready_designs.store().delete([entry[0].partition(':')[2]])
            self._read_again()

    def _storage(self):
        storage_window.Window(self.window, True)
        self.Gtk.main()                                 # until it is closed
        self._read_again()

    def _read_again(self):
        """Some were deleted, or are here again"""
        self.ready = {entry[0]: entry for entry in ready_designs.ready() + ready_designs.own()}
        self._fill_cards()

    def _read_own(self, chosen):
        self.ready = {name: entry for name, entry in self.ready.items() if entry[3] != ready_designs.OWN}
        self.ready.update({entry[0]: entry for entry in ready_designs.own()})
        self.layout = chosen
        self._fill_cards()

    def _say(self, text):
        message = self.Gtk.MessageDialog(transient_for=self.window, modal=True, text=text)
        message.add_button(_("_Close"), self.Gtk.ResponseType.CLOSE)
        message.run()
        message.destroy()

    def _busy(self, busy):
        cursor = self.Gdk.Cursor.new_from_name(self.window.get_display(), 'progress') if busy else None
        self.window.get_window().set_cursor(cursor)
        while busy and self.Gtk.events_pending():
            self.Gtk.main_iteration()

    # ---- What there is ------------------------------------------------------

    def _entries(self):
        """What fits the occasion, or what was typed: this looks everywhere"""
        ready, layouts = list(self.ready.values()), list(dl.LAYOUTS)
        words = occasions.plain(self.search.get_text()).casefold().split()
        if words:
            names = {entry[0]: _(entry[1]) + ' ' + occasions.ALSO.get(entry[0], '')
                     for entry in occasions.OCCASIONS + ready_designs.KINDS}
            sizes = ' '.join(_(entry[1]) for entry in dl.FORMATS)
            about = [(entry, ' '.join((_(entry[1]), _(entry[2]), names.get(entry[3], '')))) for entry in ready]
            about += [(entry, ' '.join([_(entry[1]), entry[1], sizes] + [
                names[kind[0]] for kind in occasions.OCCASIONS if entry[0] in kind[2]])) for entry in layouts]
            # Those with all the words. If there are none, those with the most: "microbiology workshop poster 2027"
            count = [(sum((' ' + word) in ' ' + occasions.plain(text).casefold() for word in words), entry)
                     for entry, text in about]
            best = max(number for number, _entry in count)

            def place(entry):
                """Those that were made for the occasion that was asked for come first"""
                return min([kind[2].index(entry[0]) for kind in occasions.OCCASIONS if entry[0] in kind[2] and any(
                    (' ' + word) in ' ' + occasions.plain(names[kind[0]]).casefold() for word in words)], default=99)

            def named(entry):
                """A word like "christening" also belongs to all other templates for a party"""
                return all((' ' + word) in ' ' + occasions.plain(_(entry[1]) + ' ' + entry[1]).casefold() for word in words)
            return sorted((entry for number, entry in count if number == best),
                          key=lambda entry: (place(entry), not named(entry))) if best else []
        if self.occasion:
            ready = [entry for entry in ready if self.occasion in (entry[3], entry.category)]
            names = next((entry[2] for entry in occasions.OCCASIONS if entry[0] == self.occasion), ())
            layouts = [dl.find(dl.LAYOUTS, name) for name in names]
        first = [entry for entry in ready if entry[3] == ready_designs.OWN]
        first += [entry for entry in ready if entry[3] != ready_designs.OWN and not entry[4]]
        return first + layouts + [entry for entry in ready if entry[4]]

    def _card(self, entry):
        if entry[0] not in self.ready:
            return self._layout_card(entry)
        box = self._box(spacing=4)
        pixbuf = ready_designs.picture(entry, window_parts.CARD, window_parts.CARD)
        if pixbuf:
            picture = self.Gtk.Image.new_from_pixbuf(pixbuf)
        else:
            picture = self.Gtk.Image.new_from_icon_name('image-x-generic', self.Gtk.IconSize.DIALOG)
        picture.set_size_request(-1, window_parts.CARD)     # wide ones too, so that the names are in one line
        box.pack_start(picture, False, False, 0)
        name = self._label(_(entry[1]), wrap=False, xalign=0.5, ellipsize=3, max_width_chars=18)
        box.pack_start(name, False, False, 0)
        return box

    def _show_parts(self):
        """Only what makes sense for the chosen template"""
        entry = self.ready.get(self.layout)
        self.looks.set_visible(entry is None and bool(self.layout))
        self.format_label.set_visible(entry is not None)
        self.format_label.set_text(_(entry[2]) if entry else '')
        self.kinds_fold.set_label(_("Category: %s") % self.kind_names[self.occasion])
        self.own_line.set_visible(self.occasion == ready_designs.OWN and not self.search.get_text())
        self.drop.set_sensitive(entry is not None)
        self.main.set_sensitive(bool(self.layout))

    def _fill_cards(self):
        for child in self.cards.get_children():
            child.destroy()
        entries = self._entries()
        if self.search.get_text():
            self.nothing.set_text(_("Nothing was found. Try one word, like: card, sale, photos."))
        else:
            self.nothing.set_text(_("Your own templates come here. Open a design, then choose "
                                    "File > Save as a Template, or add a file. File > Template from a Photo "
                                    "makes one out of a picture."))
        self.nothing.set_visible(not entries)
        if self.layout not in [entry[0] for entry in entries]:
            self.layout, self.palette = entries[0][0] if entries else '', None
            self._set_numbers()
            self._fill_swatches()
        self.filling = True
        _box, buttons = self._choices(entries, self._card, self.layout, self._choose, self.cards)
        for button in buttons.values():                 # a double-click opens it, as everywhere
            button.connect('button-press-event', lambda _button, event:
                           event.type == self.Gdk.EventType.DOUBLE_BUTTON_PRESS and bool(GLib.idle_add(self._open)))
        self.filling = False
        self.cards.show_all()
        self._show_parts()
        self._changed()

    def _set_numbers(self):
        """How many people and days the chosen template can begin with"""
        _fewest, most, first, parts = dl.holds(self.layout) if self.layout and self.layout not in self.ready else (0, 0, None, 0)
        self.filling = True
        for name, title, least, largest, value in (
                ('pictures', _("People") if first is not None else _("Pictures"), 0 if first else 1, most - (first or 0), 3),
                ('parts', _("Days or places"), 0, parts, 3 if self.layout == 'schedule' else 0)):
            both, label, spin = self.numbers[name]
            label.set_text(title)
            spin.get_accessible().set_name(title)
            spin.set_range(min(least, largest), largest)
            spin.set_value(value if largest > 1 else largest)
            both.set_visible(largest > 1)
        self.filling = False

    def _choose(self, name):
        self.layout, self.palette = name, None
        self._set_numbers()
        self._fill_swatches()
        self._show_parts()
        self._changed()

    def _style(self):
        palette, lettering = occasions.STYLES.get(self.layout, ('tomato', 'modern'))
        return self.palette or palette, lettering

    def _fill_swatches(self):
        for child in self.swatches.get_children():
            child.destroy()
        self.filling = True
        self._choices(dl.PALETTES, self._swatch, self._style()[0], lambda name: self._set('palette', name), self.swatches)
        self.filling = False
        self.swatches.show_all()

    def _set(self, name, value):
        setattr(self, name, value)
        self._changed()

    def _design(self):
        palette, lettering = self._style()
        first = dl.holds(self.layout)[2]
        pictures, parts = (self.numbers[name][2].get_value_as_int() for name in ('pictures', 'parts'))
        people = pictures if first is not None else 0
        return {'format': self.format, 'layout': self.layout, 'palette': palette, 'lettering': lettering,
                'words': sample(self.layout, self.occasion, people, parts), 'files': [], 'frames': pictures + (first or 0)}

    def _changed(self):
        if not self.redraw_id:
            self.redraw_id = GLib.timeout_add(40, self._redraw)

    def _redraw(self):
        self.redraw_id = 0
        if not self.layout:
            self.picture.clear()
            return False
        if self.layout in self.ready:
            self.picture.set_from_pixbuf(ready_designs.picture(self.ready[self.layout], 350, 480))
            return False
        whole = design_builder.preview(self._design(), PREVIEW)
        scale = min(350 / whole.get_width(), 480 / whole.get_height())
        self.picture.set_from_pixbuf(whole.scale_simple(round(whole.get_width() * scale), round(whole.get_height() * scale), 3))
        return False

    def _open(self):
        if not self.main.get_sensitive():
            return
        self.main.set_sensitive(False)
        self.main.set_label(_("Opening…"))
        self.window.get_window().set_cursor(self.Gdk.Cursor.new_from_name(self.window.get_display(), 'progress'))
        GLib.timeout_add(60, self._really_open)

    def _really_open(self):
        entry = self.ready.get(self.layout)
        try:
            self.opened = ready_designs.open_ready(entry) if entry else design_jobs.open_design(self._design())
        except (GLib.Error, OSError) as error:
            self._say(str(error))
            self.window.get_window().set_cursor(None)
            self.main.set_label(_("_Use this template"))
            self.main.set_sensitive(True)
            return False
        self.window.destroy()
        return False


def _run(procedure, config, _data):
    if config.get_property('run-mode') != Gimp.RunMode.INTERACTIVE:
        return procedure.new_return_values(Gimp.PDBStatusType.CALLING_ERROR,
                                           GLib.Error('This procedure only works interactively.'))
    window = Window()
    window.Gtk.main()
    easy_edit.run_after(window.opened)
    return procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())


def create_procedure(plug_in):
    procedure = Gimp.Procedure.new(plug_in, PROC_NAME, Gimp.PDBProcType.PLUGIN, _run, None)
    procedure.set_sensitivity_mask(Gimp.ProcedureSensitivityMask.ALWAYS)
    procedure.set_documentation(_("Choose a design and change its words and pictures"),
                                _("Posters, cards and posts for many occasions. Needs no AI."), PROC_NAME)
    procedure.set_menu_label(_("_Templates..."))
    procedure.set_attribution('GIMPCraft', 'GIMPCraft', '2026')
    procedure.add_menu_path('<Image>/File/Create')
    procedure.add_enum_argument('run-mode', 'Run mode', 'The run mode', Gimp.RunMode, Gimp.RunMode.INTERACTIVE,
                                GObject.ParamFlags.READWRITE)
    return procedure
