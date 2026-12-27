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
rules:   the same layouts as in "Create with AI", with sample words. Easy Edit opens with the design.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import gi
gi.require_version('Gimp', '3.0')
from gi.repository import Gimp, GLib, GObject

import design_builder
import design_jobs
import design_layouts as dl
import design_occasions as occasions
import easy_edit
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


def sample(layout, lucky=''):
    """The words that show what goes where. lucky: the occasion that was chosen"""
    fits = [entry[0] for entry in occasions.OCCASIONS if layout in entry[2]]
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
    return words


class Window(window_parts.Parts):
    def __init__(self):
        super().__init__(PROC_NAME)
        Gtk = self.Gtk
        self.opened, self.redraw_id, self.occasion = None, 0, ''
        self.layout = 'brush'
        self.format, self.palette = dl.FORMATS[0][0], None
        self.window = self._new_window(_("Templates"), PROC_NAME, 1080, 760)
        self.window.connect('destroy', lambda _window: GLib.source_remove(self.redraw_id) if self.redraw_id else None)
        whole = self._box(spacing=10, margin=14)
        self.window.add(whole)
        kinds = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=10)
        self._choices((('', N_("Everything")),) + occasions.OCCASIONS, lambda entry: self._label(_(entry[1]), wrap=False), '',
                      self._choose_occasion, kinds)
        whole.pack_start(kinds, False, False, 0)

        columns = self._box(False, 14)
        whole.pack_start(columns, True, True, 0)
        self.cards = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=8, min_children_per_line=3,
                                 homogeneous=True, valign=Gtk.Align.START)
        columns.pack_start(self._scrolled(self.cards), True, True, 0)
        side = self._box(spacing=8, width_request=360)
        columns.pack_start(side, False, False, 0)
        self.picture = Gtk.Image(vexpand=True)
        side.pack_start(self.picture, True, True, 0)
        line = self._box(False, 8)
        line.pack_start(self._label(_("Size"), wrap=False), False, False, 0)
        sizes = Gtk.ComboBoxText()
        for entry in dl.FORMATS:
            sizes.append(entry[0], _(entry[1]))
        sizes.set_active_id(self.format)
        sizes.connect('changed', lambda combo: self._set('format', combo.get_active_id()))
        line.pack_start(sizes, True, True, 0)
        side.pack_start(line, False, False, 0)
        side.pack_start(self._label(_("Colors"), wrap=False), False, False, 0)
        self.swatches = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=10)
        side.pack_start(self.swatches, False, False, 0)

        line = self._box(False, 8)
        line.pack_start(self._label(_("You change the words, pictures and colors in the next step."), 'create-dim'), True, True, 0)
        line.pack_start(self._button(_("_Close"), self.window.destroy), False, False, 0)
        self.main = self._button(_("_Use this template"), self._open, True)
        line.pack_start(self.main, False, False, 0)
        whole.pack_start(line, False, False, 0)
        self._fill_cards()
        self._fill_swatches()
        self.window.show_all()
        self._changed()

    def _choose_occasion(self, name):
        self.occasion = name
        self._fill_cards()

    def _fill_cards(self):
        for child in self.cards.get_children():
            child.destroy()
        entries = dl.LAYOUTS
        if self.occasion:
            names = next(entry[2] for entry in occasions.OCCASIONS if entry[0] == self.occasion)
            entries = [dl.find(dl.LAYOUTS, name) for name in names]
        if self.layout not in [entry[0] for entry in entries]:
            self.layout, self.palette = entries[0][0], None
            self._fill_swatches()
        self.filling = True
        self._choices(entries, self._layout_card, self.layout, self._choose, self.cards)
        self.filling = False
        self.cards.show_all()
        self._changed()

    def _choose(self, name):
        self.layout, self.palette = name, None
        self._fill_swatches()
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
        most = dl.find(dl.LAYOUTS, self.layout)[3]
        return {'format': self.format, 'layout': self.layout, 'palette': palette, 'lettering': lettering,
                'words': sample(self.layout, self.occasion), 'files': [], 'frames': min(most, 4)}

    def _changed(self):
        if not self.redraw_id:
            self.redraw_id = GLib.timeout_add(40, self._redraw)

    def _redraw(self):
        self.redraw_id = 0
        whole = design_builder.preview(self._design(), PREVIEW)
        scale = min(350 / whole.get_width(), 480 / whole.get_height())
        self.picture.set_from_pixbuf(whole.scale_simple(round(whole.get_width() * scale), round(whole.get_height() * scale), 3))
        return False

    def _open(self):
        self.main.set_sensitive(False)
        self.window.get_window().set_cursor(self.Gdk.Cursor.new_from_name(self.window.get_display(), 'progress'))
        GLib.timeout_add(60, self._really_open)

    def _really_open(self):
        self.opened = design_jobs.open_design(self._design())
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
                                _("Posters, cards and posts for many occasions. Needs no AI and no internet."), PROC_NAME)
    procedure.set_menu_label(_("_Templates..."))
    procedure.set_attribution('GIMPCraft', 'GIMPCraft', '2026')
    procedure.add_menu_path('<Image>/File/Create')
    procedure.add_enum_argument('run-mode', 'Run mode', 'The run mode', Gimp.RunMode, Gimp.RunMode.INTERACTIVE,
                                GObject.ParamFlags.READWRITE)
    return procedure
