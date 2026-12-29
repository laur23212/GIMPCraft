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

"""Free pictures: search photos, museum art, textures and icons, and put one into the image.

exports: PROC_NAME, create_procedure, Window, choose, put, named_file
used_by: local-ai.py, easy_edit.py
rules:   photo_sources.py knows where to look, this only shows what was found. The internet is asked when the person
         searches, never before. Everything that waits for it runs on another thread.
agent:   claude-opus-5-6 | anthropic | 2026-12-28 | created
"""

import concurrent.futures
import os
import re
import shutil
import threading

import gi
gi.require_version('Gimp', '3.0')
from gi.repository import GdkPixbuf, Gimp, Gio, GLib

import design_builder
import design_jobs
import photo_sources
import window_parts

def N_(message): return message
def _(message): return GLib.dgettext(None, message)

PROC_NAME = 'python-fu-free-pictures'
DROP_SECONDS = 20           # the program waits longer than this for what is dropped
COUNT, THUMB = 24, 132

# (kind, name, {topic: what is searched})
KINDS = (
    ('photo', N_("Photos"), (
        (N_("Church"), 'orthodox church'), (N_("Candles"), 'candles'), (N_("Flowers"), 'flowers'),
        (N_("Wedding"), 'wedding'), (N_("Mountains"), 'mountains'), (N_("Sea"), 'sea'), (N_("Forest"), 'forest'),
        (N_("Sky"), 'sky'), (N_("Autumn"), 'autumn'), (N_("Winter"), 'winter'), (N_("Coffee"), 'coffee'),
        (N_("Bread"), 'bread'), (N_("Books"), 'books'), (N_("City"), 'city'))),
    ('art', N_("Museum art"), (
        (N_("Icons of saints"), 'byzantine icon'), (N_("Virgin Mary"), 'virgin and child'), (N_("Angels"), 'angel'),
        (N_("Landscapes"), 'landscape painting'), (N_("Flowers"), 'flowers painting'), (N_("Village"), 'village'),
        (N_("Sea"), 'sea painting'), (N_("Winter"), 'winter landscape'), (N_("Portraits"), 'portrait painting'),
        (N_("Music"), 'music'), (N_("Pottery"), 'pottery'))),
    ('texture', N_("Textures"), (
        (N_("Wood"), 'wood'), (N_("Stone"), 'stone'), (N_("Marble"), 'marble'),
        (N_("Brick"), 'brick'), (N_("Fabric"), 'fabric'), (N_("Leather"), 'leather'), (N_("Wall"), 'plaster'),
        (N_("Concrete"), 'concrete'),
        (N_("Metal"), 'metal'), (N_("Sand"), 'sand'), (N_("Grass"), 'grass'), (N_("Leaves"), 'leaves'))),
    ('icon', N_("Icons"), (
        (N_("Church"), 'church'), (N_("Cross"), 'cross'), (N_("Candles"), 'candle'), (N_("Heart"), 'heart'),
        (N_("Star"), 'star'), (N_("Flowers"), 'flower'), (N_("Phone"), 'phone'), (N_("Place"), 'location'),
        (N_("Date"), 'calendar'), (N_("Music"), 'music'), (N_("Coffee"), 'coffee'), (N_("Gift"), 'gift'))),
    ('space', N_("Space"), (
        (N_("Earth"), 'earth from space'), (N_("Moon"), 'moon'), (N_("Stars"), 'stars'), (N_("Galaxy"), 'galaxy'),
        (N_("Nebula"), 'nebula'), (N_("Rocket"), 'rocket launch'), (N_("Astronaut"), 'astronaut'))),
)
# (name of the key or '', website, what it has, page with the key, how to get it)
SOURCES = (
    ('pixabay', 'Pixabay', N_("Many more photos, also in Romanian"), 'https://pixabay.com/api/docs/#api_search_images',
     N_("1. Open the Pixabay page and sign in.  2. Copy the key that is shown in green next to “key”.  3. Paste it here.")),
    ('smithsonian', 'Smithsonian', N_("Museum art. With your own key you can search it more often."),
     'https://api.data.gov/signup/', N_("1. Open the page and type your name and email.  2. The key comes by email.  "
                                        "3. Paste it here.")),
    ('europeana', 'Europeana', N_("Museums of Europe. With your own key you can search it more often."),
     'https://apis.europeana.eu/', N_("1. Open the page and ask for a key.  2. Paste it here.")),
    ('', 'Wikimedia Commons, Openverse', N_("Photos"), '', ''),
    ('', 'The Met, Cleveland Museum of Art', N_("Museum art"), '', ''),
    ('', 'Internet Archive', N_("Museum art. Only works that are certainly free to use."), '', ''),
    ('', 'NASA', N_("Space"), '', ''),
    ('', 'Poly Haven', N_("Textures"), '', ''),
    ('', 'Iconify', N_("Icons"), '', ''),
)
FRAMES = ('photo', 'art', 'texture', 'space')       # an icon does not fill a frame


# ---- Into the image ---------------------------------------------------------

def _scale(source, page, kind):
    """A texture covers the page, everything else fits on it"""
    sides = [side / own for side, own in zip(page, (source.get_width(), source.get_height()))]
    return max(sides) if kind == 'texture' else 0.3 * min(sides) if kind == 'icon' else min(sides)


def put(image, path, name, kind='photo'):
    """As a layer above the one that is chosen"""
    if image.get_base_type() == Gimp.ImageBaseType.INDEXED:
        raise RuntimeError(_("This picture can only have a few colors. Choose Image > Mode > RGB first."))
    source = design_builder.load_picture(path)
    page = image.get_width(), image.get_height()
    scale = _scale(source, page, kind)
    width, height = (max(1, round(side * scale)) for side in (source.get_width(), source.get_height()))
    if kind == 'icon':                              # drawn again, so that its edges are sharp
        source = GdkPixbuf.Pixbuf.new_from_file_at_scale(path, width, height, True)
        width, height = source.get_width(), source.get_height()
    elif (width, height) != (source.get_width(), source.get_height()):
        source = source.scale_simple(width, height, GdkPixbuf.InterpType.HYPER if scale < 1 else
                                     GdkPixbuf.InterpType.BILINEAR)
    chosen = [layer for layer in image.get_selected_layers() if layer.get_parent() is None]
    image.undo_group_start()
    try:
        layer = Gimp.Layer.new_from_pixbuf(image, name, source, 100, Gimp.LayerMode.NORMAL, 0, 0)
        image.insert_layer(layer, None, image.get_item_position(chosen[0]) if chosen else 0)
        layer.set_offsets((page[0] - width) // 2, (page[1] - height) // 2)
        image.set_selected_layers([layer])
    finally:
        image.undo_group_end()
    return layer


def named_file(path, title, folder, page=None, kind='photo'):
    """A copy with a name that people understand, because the layer gets the name of the file. It is made so that the
    program has nothing to ask at a drop: icons become PNG, else it asks for a size, and photos get the colors of the
    page and stand upright. page: its size. A larger picture is made to fit, else it would hide everything."""
    title = re.sub(r'[^\w\s,()-]', ' ', title)
    title = ' '.join(title.split())[:60].strip(' .-') or 'picture'
    own = os.path.join(folder, 'drag', os.path.basename(path).partition('.')[0][:12] +
                       ('-%dx%d-%s' % (*page, kind) if page else ''))
    os.makedirs(own, exist_ok=True)
    extension = os.path.splitext(path)[1]
    named = os.path.join(own, title + ('.png' if extension == '.svg' else extension))
    if not os.path.isfile(named):
        part = named + '.part'
        picture = GdkPixbuf.Pixbuf.new_from_file(path)
        scale = _scale(picture.apply_embedded_orientation() or picture, page, kind) if page else 1
        if extension == '.svg':
            width = max(16, round(picture.get_width() * scale))
            GdkPixbuf.Pixbuf.new_from_file_at_scale(path, width, -1, True).savev(part, 'png', [], [])
        else:
            if scale < 1 or picture.get_option('icc-profile') or picture.get_option('orientation') not in (None, '1'):
                jpeg = extension != '.png'
                picture = design_builder.load_picture(path)
                if scale < 1:
                    picture = picture.scale_simple(*(max(1, round(side * scale)) for side in (
                        picture.get_width(), picture.get_height())), GdkPixbuf.InterpType.HYPER)
                picture.savev(part, 'jpeg' if jpeg else 'png', ['quality'] if jpeg else [], ['95'] if jpeg else [])
            else:
                shutil.copyfile(path, part)
        os.replace(part, named)
    return named


def new_image(path, name):
    source = design_builder.load_picture(path)
    image = Gimp.Image.new(source.get_width(), source.get_height(), Gimp.ImageBaseType.RGB)
    image.undo_disable()
    image.insert_layer(Gimp.Layer.new_from_pixbuf(image, name, source, 100, Gimp.LayerMode.NORMAL, 0, 0), None, 0)
    image.undo_enable()
    return image


# ---- The window -------------------------------------------------------------

class Window(window_parts.Parts):
    """over: the window that wants a picture, else it goes into the image"""

    def __init__(self, image=None, over=None):
        super().__init__(PROC_NAME)
        Gtk = self.Gtk
        self.image = image if image and image.is_valid() else None
        self.over = over
        self.picked = None                          # (path, name), for the window that asked
        self.kind = 'photo'
        self.chosen = None
        self.files = {}                             # {id: the file for a drag, maybe on its way}
        self.pool = concurrent.futures.ThreadPoolExecutor(2)
        self.job = self.asked = 0                   # only what was asked last counts
        self.window = self._new_window(_("Free pictures"), PROC_NAME, 860, 720, over)
        self.window.connect('destroy', self._on_destroy)
        whole = self._box(spacing=10, margin=14)
        self.sources = self._box(spacing=12, margin=14)
        back = self._box(margin=14)
        back.pack_start(self._scrolled(self.sources), True, True, 0)
        line = self._box(False)
        line.pack_end(self._button(_("_Back to the Pictures"), self._show_pictures, True), False, False, 0)
        back.pack_start(line, False, False, 0)
        self.pages = Gtk.Stack()
        self.pages.add_named(whole, 'pictures')
        self.pages.add_named(back, 'sources')
        self.window.add(self.pages)

        kinds = [entry for entry in KINDS if not over or entry[0] in FRAMES]
        box, self.kinds = self._choices(kinds, lambda entry: self._label(_(entry[1]), wrap=False), self.kind, self._set_kind)
        line = self._box(False)
        line.pack_start(box, True, True, 0)
        line.pack_start(self._button(_("_Sources…"), self._show_sources), False, False, 0)
        whole.pack_start(line, False, False, 0)
        line = self._box(False)
        self.query = Gtk.SearchEntry(hexpand=True, placeholder_text=_("What are you looking for?"))
        self.query.connect('activate', lambda _entry: self._typed())
        line.pack_start(self.query, True, True, 0)
        line.pack_start(self._button(_("Searc_h"), self._typed), False, False, 0)
        whole.pack_start(line, False, False, 0)
        self.topics = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=14, row_spacing=0,
                                  column_spacing=0)
        whole.pack_start(self.topics, False, False, 0)

        self.cards = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=10, min_children_per_line=3,
                                 homogeneous=True, valign=Gtk.Align.START)
        self.hint = self._label(_("Click a topic above, or type what you are looking for."), 'create-dim', xalign=0.5,
                                justify=Gtk.Justification.CENTER)
        self.spinner = Gtk.Spinner(halign=Gtk.Align.CENTER, width_request=32, height_request=32)
        waiting = self._box(spacing=12, valign=Gtk.Align.CENTER)
        waiting.pack_start(self.spinner, False, False, 0)
        waiting.pack_start(self.hint, False, False, 0)
        self.stack = Gtk.Stack(vexpand=True)
        self.stack.add_named(waiting, 'hint')
        self.stack.add_named(self._scrolled(self.cards), 'cards')
        whole.pack_start(self.stack, True, True, 0)
        self.more = self._box(False, 8)
        self.more.pack_start(self._label(_("Want many more photos? Connect Pixabay, it is free."), 'create-dim'), True, True, 0)
        self.more.pack_start(self._button(_("Connect Pixabay…"), lambda: self._show_sources('pixabay')), False, False, 0)
        whole.pack_start(self.more, False, False, 0)

        self.note = self._label(_("Free to use, also on posters you print. Only your search words go to the internet.") if over else
                                _("Free to use, also on posters you print. You can also drag a picture onto your page or "
                                  "into the Layers panel."),
                                'create-dim')
        whole.pack_start(self.note, False, False, 0)
        line = self._box(False, 8)
        self.place = Gtk.ComboBoxText()
        if self.image and not over:
            self.place.append('here', _("In the open image"))
            self.place.append('new', _("As a new image"))
            self.place.set_active_id('here')
            line.pack_start(self.place, False, False, 0)
        self.stay = Gtk.CheckButton(label=_("_Keep open"), use_underline=True, active=os.path.exists(self._stay_file()),
                                    tooltip_text=_("This window stays open after a picture was used"))
        self.stay.connect('toggled', self._on_stay)
        if not over:
            line.pack_start(self.stay, False, False, 0)
        line.pack_start(self._box(), True, True, 0)
        line.pack_start(self._button(_("_Close"), self.window.destroy), False, False, 0)
        self.main = self._button(_("_Use This Picture"), self._use, True, sensitive=False)
        line.pack_start(self.main, False, False, 0)
        whole.pack_start(line, False, False, 0)
        self._show_topics()
        self.window.show_all()
        self._show_more()
        self.query.grab_focus()

    def _on_destroy(self, _window):
        self.job = self.asked = -1
        self.pool.shutdown(wait=False)

    def _stay_file(self):
        return os.path.join(design_jobs.folder(), 'pictures-stay-open')

    def _on_stay(self, button):
        if button.get_active():
            os.makedirs(design_jobs.folder(), exist_ok=True)
            open(self._stay_file(), 'w').close()
        elif os.path.exists(self._stay_file()):
            os.remove(self._stay_file())

    def _set_kind(self, kind):
        self.kind = kind
        self._show_topics()
        self._show_more()
        words = self.query.get_text().strip()
        if words:
            self._typed()

    def _show_topics(self):
        for child in self.topics.get_children():
            child.destroy()
        for title, words in next(entry[2] for entry in KINDS if entry[0] == self.kind):
            def clicked(title=title, words=words):
                self.query.set_text(_(title))
                self._search(words, '')
            button = self._button(_(title), clicked, relief=self.Gtk.ReliefStyle.NONE)
            button.set_use_underline(False)
            self.topics.add(button)
        self.topics.show_all()

    # ---- Searching ----------------------------------------------------------

    def _work(self, job, done):
        """job runs on another thread. done(result, error) comes back here, if nothing else was asked since"""
        self.job += 1
        number = self.job

        def finish(result, error):
            if number == self.job:
                done(result, error)
            return False

        def run():
            try:
                result, error = job(), None
            except Exception as problem:            # a thread must not end in silence
                result, error = None, problem
            GLib.idle_add(finish, result, error)
        threading.Thread(target=run, daemon=True).start()

    def _wait(self, text, busy=True):
        self.hint.set_text(text)
        (self.spinner.start if busy else self.spinner.stop)()
        self.stack.set_visible_child_name('hint')

    def _typed(self):
        words = self.query.get_text().strip()
        if not words:
            self.query.grab_focus()
            return
        title = photo_sources._plain(words)
        for topic, meant in next(entry[2] for entry in KINDS if entry[0] == self.kind):
            if photo_sources._plain(_(topic)) == title:
                self._search(meant, '')
                return
        self._search(words, window_parts.language())

    def _search(self, words, language):
        kind, keys, folder = self.kind, design_jobs.picture_keys(), design_jobs.cache()
        self._pick(None)
        for child in self.cards.get_children():
            child.destroy()
        self._wait(_("Looking for pictures…"))
        self.asked += 1
        asked = self.asked

        def job():
            found = photo_sources.search(words, kind, COUNT, folder, keys, language, museums=False)

            def show(picture):
                if asked == self.asked:
                    self._add_card(picture)
                return False
            photo_sources.fetch_small(found, folder, lambda picture: GLib.idle_add(show, picture)
                                      if picture['small'] else None)
            return found

        def done(_found, error):
            self.spinner.stop()
            if self.cards.get_children():
                return
            if error:
                self._wait(_("The photo website is busy or does not answer. Try again in a few minutes, connect Pixabay "
                             "below, or look at Museum art.") if kind == 'photo' and 'pixabay' not in keys else
                           _("The picture websites do not answer. Check the internet connection, or try again later."), False)
            else:
                self._wait(_("Nothing was found. Try one simple word, like “flower”."), False)
        self._work(job, done)

    def _add_card(self, picture):
        try:
            thumb = GdkPixbuf.Pixbuf.new_from_file_at_size(picture['small'], THUMB, THUMB)
        except GLib.Error:
            return
        button = self.Gtk.RadioButton.new_from_widget(next((child.get_child() for child in self.cards.get_children()), None))
        button.set_mode(False)
        button.set_relief(self.Gtk.ReliefStyle.NONE)
        button.get_style_context().add_class('create-choice')
        image = self.Gtk.Image.new_from_pixbuf(thumb)
        image.set_size_request(THUMB, THUMB)
        button.add(image)
        text = '%s\n%s' % (picture['title'], photo_sources.credit(picture))
        button.set_tooltip_text(text)
        button.get_accessible().set_name(text)
        if not self.over:
            self._can_drag(button, picture, thumb)
        first = not self.cards.get_children()
        button.connect('clicked', lambda _button: self._pick(picture))
        button.connect('button-press-event', lambda _button, event:
                       (self._pick(picture), self._use()) and False if event.type == self.Gdk.EventType.DOUBLE_BUTTON_PRESS else False)
        self.cards.add(button)
        self.cards.show_all()
        if first:                                   # GTK presses the first one, that is no choice yet
            self.stack.set_visible_child_name('cards')
            self._pick(picture)

    def _pick(self, picture):
        self.chosen = picture
        self.main.set_sensitive(picture is not None)
        if picture:
            size = ' · %d × %d' % (picture['width'], picture['height']) if picture.get('width') and self.kind != 'icon' else ''
            self.note.set_text('%s\n%s%s' % (picture['title'], photo_sources.credit(picture), size))

    # ---- The websites and their keys ----------------------------------------

    def _show_more(self):
        """The line under the photos"""
        self.more.set_visible(self.kind == 'photo' and 'pixabay' not in design_jobs.picture_keys())

    def _show_sources(self, form='', problem=''):
        """All websites, and where a person puts in their own keys. form: the one whose key is asked for"""
        for child in self.sources.get_children():
            child.destroy()
        keys = design_jobs.picture_keys()
        self.sources.pack_start(self._label(_("Where the pictures come from"), 'create-title'), False, False, 0)
        self.sources.pack_start(self._label(_("Everything works without a key, only Pixabay needs one. A key is free, stays "
                                              "on this computer and is only sent to its own website."), 'create-dim'),
                                False, False, 0)
        for name, title, about, page, steps in SOURCES:
            line = self._box(False, 12)
            text = self._box(spacing=2)
            text.pack_start(self._label(title), False, False, 0)
            text.pack_start(self._label(_(about), 'create-dim'), False, False, 0)
            line.pack_start(text, True, True, 0)
            state = _("Your key is used") if name in keys else _("Needs your key") if name == 'pixabay' else _("Ready")
            line.pack_start(self._label(state, 'create-dim', wrap=False), False, False, 0)
            if name in keys:
                line.pack_start(self._button(_("Remove Key"), lambda name=name: (
                    photo_sources.save_key(design_jobs.folder(), name, ''), self._show_sources())), False, False, 0)
            elif name and form != name:
                line.pack_start(self._button(_("Add Key…"), lambda name=name: self._show_sources(name)), False, False, 0)
            self.sources.pack_start(line, False, False, 0)
            if name and form == name:
                self._add_form(name, title, page, steps, problem)
        self.sources.show_all()
        self.pages.set_visible_child_name('sources')

    def _add_form(self, name, title, page, steps, problem):
        self.sources.pack_start(self._label(_(steps), max_width_chars=100), False, False, 0)
        line = self._box(False, 8)
        entry = self.Gtk.Entry(hexpand=True, placeholder_text=_("Paste your key here"))
        entry.connect('activate', lambda _entry: self._connect(name, title, entry.get_text().strip()))
        line.pack_start(self._button(_("Open the Page"), lambda: self._open_page(name, page)), False, False, 0)
        line.pack_start(entry, True, True, 0)
        line.pack_start(self._button(_("C_onnect"), lambda: self._connect(name, title, entry.get_text().strip())), False, False, 0)
        line.pack_start(self._button(_("Cancel"), self._show_sources), False, False, 0)
        self.sources.pack_start(line, False, False, 0)
        if problem:
            self.sources.pack_start(self._label(problem), False, False, 0)
        GLib.idle_add(entry.grab_focus)

    def _show_pictures(self):
        self.pages.set_visible_child_name('pictures')
        self._show_more()

    def _open_page(self, name, page):
        # the browser needs its own libraries, not the ones of our package
        context = Gio.AppLaunchContext()
        for variable in ('LD_PRELOAD', 'GIO_MODULE_DIR', 'GTK_PATH', 'GTK_IM_MODULE_FILE', 'GI_TYPELIB_PATH',
                         'GDK_PIXBUF_MODULEDIR', 'GDK_PIXBUF_MODULE_FILE') if os.environ.get('APPDIR') else ():
            context.unsetenv(variable)
        try:
            Gio.AppInfo.launch_default_for_uri(page, context)
            text = _("The page opens in your browser now. If you do not see it, paste this address there. "
                     "It is copied already:")
        except GLib.Error as error:
            text = _("The browser could not be started (%s). Paste this address into it. "
                     "It is copied already:") % error.message
        self.Gtk.Clipboard.get(self.Gdk.SELECTION_CLIPBOARD).set_text(page, -1)
        self._show_sources(name, '%s\n%s' % (text, page))

    def _connect(self, name, title, key):
        """Tries the key first, so that a wrong one is noticed here"""
        if not key:
            return
        self.sources.set_sensitive(False)
        ask = {'pixabay': lambda: photo_sources._pixabay('flower', 3, key, 'en'),
               'smithsonian': lambda: photo_sources._smithsonian('flower', 3, key),
               'europeana': lambda: photo_sources._europeana('flower', 3, key)}[name]

        def done(_result, error):
            self.sources.set_sensitive(True)
            if error:
                wrong = getattr(error, 'code', 0) in (400, 401, 403)
                self._show_sources(name, (_("%s does not know this key. Copy all of it and try again.") if wrong else
                                          _("%s does not answer. Check the internet connection.")) % title)
                return
            photo_sources.save_key(design_jobs.folder(), name, key)
            self._show_sources()
        self._work(ask, done)

    # ---- Dragging -----------------------------------------------------------

    def _can_drag(self, button, picture, thumb):
        """Onto the picture or into the Layers panel. The program gets a file, as from a file manager."""
        Gtk, Gdk = self.Gtk, self.Gdk
        button.drag_source_set(Gdk.ModifierType.BUTTON1_MASK, [], Gdk.DragAction.COPY)
        button.drag_source_add_uri_targets()
        button.connect('drag-begin', self._on_drag, picture, thumb)
        button.connect('drag-data-get', self._on_drop, picture)

    def _on_drag(self, _button, context, picture, thumb):
        self.Gtk.drag_set_icon_pixbuf(context, thumb, thumb.get_width() // 2, thumb.get_height() // 2)
        self._pick(picture)
        self.note.set_text(_("Drop it on your picture or in the Layers panel."))
        self._get_file(picture)

    def _get_file(self, picture):
        """Starts when the drag starts, so that it is mostly there at the drop"""
        if picture['id'] not in self.files:
            folder, kind = design_jobs.cache(), self.kind
            page = (self.image.get_width(), self.image.get_height()) if self.image and self.image.is_valid() else None
            self.files[picture['id']] = self.pool.submit(
                lambda: named_file(photo_sources.fetch(picture, folder, 'url'), picture['title'], folder, page, kind))
        return self.files[picture['id']]

    def _on_drop(self, _button, _context, data, _info, _time, picture):
        try:
            path = self._get_file(picture).result(DROP_SECONDS)
        except Exception as problem:            # also when it takes too long. Then it goes on, for the next try
            if not isinstance(problem, concurrent.futures.TimeoutError):
                self.files.pop(picture['id'], None)
                self.note.set_text(_("This picture could not be downloaded. Try again, or choose another one."))
            else:
                self.note.set_text(_("This picture is large and still on its way. Drag it again in a moment."))
            return
        data.set_uris([GLib.filename_to_uri(path, None)])
        self.note.set_text(_("Added as a new layer."))

    # ---- Done ---------------------------------------------------------------

    def _use(self):
        picture = self.chosen
        if not picture or not self.main.get_sensitive():
            return
        self.main.set_sensitive(False)
        self.note.set_text(_("Getting the picture in full size…"))
        name = picture['title'][:60] or _("Picture")

        def done(path, error):
            if not error:
                try:
                    self._place(path, name)
                    if self.over or not self.stay.get_active():
                        self.window.destroy()
                    else:
                        self.note.set_text(_("Added as a new layer.") if self.place.get_active_id() == 'here' else
                                           _("Opened as a new image."))
                        self.main.set_sensitive(True)
                    return
                except (GLib.Error, RuntimeError, TypeError) as problem:
                    error = problem
            self.note.set_text(_("This picture could not be downloaded. Try again, or choose another one.")
                               if isinstance(error, photo_sources.SourceError) else str(error))
            self.main.set_sensitive(True)
        self._work(lambda: photo_sources.fetch(picture, design_jobs.cache(), 'url'), done)

    def _place(self, path, name):
        if self.over:
            self.picked = path, name
        elif self.place.get_active_id() == 'here':
            if not self.image.is_valid():
                raise RuntimeError(_("That image is closed. Choose “As a new image”, or drag the picture."))
            put(self.image, path, name, self.kind)
        else:
            Gimp.Display.new(new_image(path, name))
        Gimp.displays_flush()


def choose(over):
    """For another window. (path, name), or None"""
    window = Window(over=over)
    window.Gtk.main()
    return window.picked


def _run(procedure, run_mode, image, _drawables, _config, _data):
    if run_mode != Gimp.RunMode.INTERACTIVE:
        return procedure.new_return_values(Gimp.PDBStatusType.CALLING_ERROR,
                                           GLib.Error('This procedure only works interactively.'))
    Window(image).Gtk.main()
    return procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())


def create_procedure(plug_in):
    procedure = Gimp.ImageProcedure.new(plug_in, PROC_NAME, Gimp.PDBProcType.PLUGIN, _run, None)
    procedure.set_sensitivity_mask(Gimp.ProcedureSensitivityMask.ALWAYS)
    procedure.set_documentation(_("Search photos, museum art, textures and icons that everybody may use"),
                                _("From Wikimedia Commons, museums, the Internet Archive, NASA, Poly Haven, Iconify and, with your own key, Pixabay."),
                                PROC_NAME)
    procedure.set_menu_label(_("_Free Pictures..."))
    procedure.set_attribution('GIMPCraft', 'GIMPCraft', '2026')
    procedure.add_menu_path('<Image>/File/Create')
    procedure.add_menu_path('<Image>/Layer')
    procedure.add_menu_path('<Image>/Windows')
    return procedure
