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

exports: PROC_NAME, create_procedure, Window, choose, add, put, places, named_file
used_by: local-ai.py, easy_edit.py
rules:   photo_sources.py knows where to look, this only shows what was found. The internet is asked when the person
         searches, never before. Everything that waits for it runs on another thread.
         places() offers only what makes sense for the image that is open.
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
COUNT, MOST, THUMB = 24, 96, 144      # a search, all that can be shown of it, and how large

# (kind, name, {topic: what is searched})
KINDS = (
    ('photo', N_("Photos"), (
        (N_("Church"), 'orthodox church'), (N_("Candles"), 'candles'), (N_("Flowers"), 'flowers'),
        (N_("Wedding"), 'wedding'), (N_("Mountains"), 'mountains'), (N_("Sea"), 'sea'), (N_("Forest"), 'forest'),
        (N_("Sky"), 'sky'), (N_("Autumn"), 'autumn'), (N_("Winter"), 'winter'), (N_("Coffee"), 'coffee'),
        (N_("Bread"), 'bread'), (N_("Books"), 'books'), (N_("Science"), 'laboratory microscope'),
        (N_("University"), 'university building'), (N_("City"), 'city'))),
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

EFFECT = 'gimpcraft-adjustment-layer'       # app/core/gimpadjustmentlayer.h
CLIP = 'gimpcraft-clipping-mask'            # app/core/gimpimage-pro-jobs.c


def _has(layer, wanted):
    """The layer, or one that is in it"""
    return wanted(layer) or layer.is_group() and any(_has(child, wanted) for child in layer.get_children())


def _is_effect(layer):
    return layer.get_parasite(EFFECT) is not None


def _is_shape(layer):
    """Something that a picture can fill: part of it is empty, and part is not"""
    if layer.is_group() or _is_effect(layer) or not layer.has_alpha():
        return False
    small = layer.get_thumbnail(48, 48, Gimp.PixbufTransparency.KEEP_ALPHA)
    data, line, step = small.get_pixels(), small.get_rowstride(), small.get_n_channels()
    if step < 4:
        return layer.get_width() < layer.get_image().get_width() or layer.get_height() < layer.get_image().get_height()
    seen = [data[y * line + x * step + 3] for y in range(small.get_height()) for x in range(small.get_width())]
    page = layer.get_image()
    smaller = layer.get_width() < 0.9 * page.get_width() or layer.get_height() < 0.9 * page.get_height()
    return max(seen) > 128 and (smaller or min(seen) < 64)


def places(image):
    """Where a picture can go: [(id, name, what that means, the layer it is about or None)]"""
    import easy_edit                                # which needs this file too
    found, chosen = [], image.get_selected_layers()
    parents = set()
    for layer in chosen:
        while layer:
            parents.add(layer.get_id())
            layer = layer.get_parent()
    frames = easy_edit.frames(image)
    frames.sort(key=lambda frame: (frame.get_id() not in parents, easy_edit.Picture(frame).layer is not None))
    for frame in frames[:6]:
        name = frame.get_name()
        found.append(('frame', _("Inside “%s”") % name if len(frames) > 1 else _("Inside the picture area"),
                      _("Fills this part of the design. You can move and zoom it later."), frame))
    # A text is only filled if it is large. The small ones of a template are chosen by chance
    if len(chosen) == 1 and not any(frame.get_id() in parents for frame in frames) and _is_shape(chosen[0]) and not (
            chosen[0].is_text_layer() and (frames or chosen[0].get_height() < image.get_height() / 8)):
        found.append(('shape', _("Inside “%s”") % chosen[0].get_name(), _("The picture is only seen where this layer is."),
                      chosen[0]))
    under = _under(image)
    if under:
        words, effects = under[1:]
        found.append(('under', _("Behind the words, under the effects") if words and effects else
                      _("Behind the words") if words else _("Under the effects"),
                      _("The words stay readable, and the effects change this picture too.") if words and effects else
                      _("The words stay readable on top of it.") if words else
                      _("The effects change this picture too."), None))
    found.append(('top', _("On top of everything"), _("Covers what is below it. Drag it to where you want it."), None))
    found.append(('new', _("As a new image"), _("What is open now stays as it is."), None))
    return found


def _under(image):
    """(position below all words and effects, are there words, are there effects), or None"""
    layers = image.get_layers()
    words = [_has(layer, lambda item: item.is_text_layer()) for layer in layers]
    effects = [_has(layer, _is_effect) for layer in layers]
    lowest = max((place for place in range(len(layers)) if words[place] or effects[place]), default=-1)
    return (lowest + 1, any(words), any(effects)) if lowest >= 0 else None


def spot(image, place, layer):
    """A small page on which one sees where that is"""
    small = image.get_thumbnail(64, 64, Gimp.PixbufTransparency.SMALL_CHECKS)
    if small.get_has_alpha():
        small = small.composite_color_simple(small.get_width(), small.get_height(), GdkPixbuf.InterpType.NEAREST, 255, 8,
                                             0xffffff, 0xffffff)
    width, height = small.get_width(), small.get_height()
    faint = small.copy()
    faint.fill(0x9aa0a8ff)
    if place == 'new':
        return faint
    if layer:
        import easy_edit
        if place == 'frame':
            x, y, w, h = easy_edit.Picture(layer).box
        else:
            _ok, x, y = layer.get_offsets()
            w, h = layer.get_width(), layer.get_height()
    else:
        x, y, w, h = (0.2 * image.get_width(), 0.2 * image.get_height(), 0.6 * image.get_width(), 0.6 * image.get_height()) \
            if place == 'top' else (0, 0, image.get_width(), image.get_height())
    a, b = width / image.get_width(), height / image.get_height()
    left, top = min(width - 2, max(0, round(x * a))), min(height - 2, max(0, round(y * b)))
    w, h = min(width - left, max(2, round(w * a))), min(height - top, max(2, round(h * b)))
    faint.composite(small, 0, 0, width, height, 0, 0, 1, 1, GdkPixbuf.InterpType.NEAREST, 90)
    blue = small.new_subpixbuf(left, top, w, h)
    if place == 'under':                            # the page shines through
        color = blue.copy()
        color.fill(0x2a7be4ff)
        color.composite(blue, 0, 0, w, h, 0, 0, 1, 1, GdkPixbuf.InterpType.NEAREST, 110)
    else:
        blue.fill(0x2a7be4ff)
    return small


def add(image, path, name, kind='photo', place='top', target=None):
    """Puts the picture where places() said"""
    if place == 'new':
        Gimp.Display.new(new_image(path, name))
    elif place == 'frame':
        import easy_edit
        picture = easy_edit.Picture(target)
        try:
            picture.put(path, name)
        finally:
            picture.close()
        if picture.layer:
            image.set_selected_layers([picture.layer])
    elif place == 'shape':
        _put_inside(image, path, name, target)
    else:
        under = _under(image) if place == 'under' else None
        put(image, path, name, kind, under[0] if under else 0)


def _put_inside(image, path, name, base):
    """As app/core/gimpimage-pro-jobs.c makes a clipping mask, so that Layer > Clipping Mask can take it away again"""
    source = design_builder.load_picture(path)
    width, height = base.get_width(), base.get_height()
    scale = max(width / source.get_width(), height / source.get_height())
    wide, tall = max(1, round(source.get_width() * scale)), max(1, round(source.get_height() * scale))
    source = source.scale_simple(wide, tall, GdkPixbuf.InterpType.HYPER if scale < 1 else GdkPixbuf.InterpType.BILINEAR)
    parent, position = base.get_parent(), image.get_item_position(base)
    _ok, x, y = base.get_offsets()
    image.undo_group_start()
    try:
        group = parent
        if not (parent and parent.get_parasite(CLIP)):
            group = Gimp.GroupLayer.new(image, _("Clipped to %s") % base.get_name())
            image.insert_layer(group, parent, position)
            group.attach_parasite(Gimp.Parasite.new(CLIP, Gimp.PARASITE_PERSISTENT | Gimp.PARASITE_UNDOABLE, b'1'))
            image.reorder_item(base, group, 0)
        layer = Gimp.Layer.new_from_pixbuf(image, name, source, 100, Gimp.LayerMode.NORMAL, 0, 0)
        image.insert_layer(layer, group, 0)
        layer.set_offsets(x + (width - wide) // 2, y + (height - tall) // 2)
        layer.set_composite_mode(Gimp.LayerCompositeMode.CLIP_TO_BACKDROP)
        image.set_selected_layers([layer])
    finally:
        image.undo_group_end()
    return layer


def _scale(source, page, kind):
    """A texture covers the page, everything else fits on it"""
    sides = [side / own for side, own in zip(page, (source.get_width(), source.get_height()))]
    return max(sides) if kind == 'texture' else 0.3 * min(sides) if kind == 'icon' else min(sides)


def put(image, path, name, kind='photo', position=0):
    """As a layer of its own. position: how many are above it"""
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
    image.undo_group_start()
    try:
        layer = Gimp.Layer.new_from_pixbuf(image, name, source, 100, Gimp.LayerMode.NORMAL, 0, 0)
        image.insert_layer(layer, None, position)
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

STYLE = b"""
.pictures-side { background: alpha(currentColor, 0.05); border-right: 1px solid alpha(currentColor, 0.12); }
.pictures-side button { padding: 4px 8px; }
.pictures-side button:not(:checked):not(:hover) { background: none; }
.pictures-side label { background: none; }
.pictures-notice { padding: 7px 10px; border-radius: 6px; background: alpha(@theme_selected_bg_color, 0.18); }
.pictures-add { min-width: 26px; min-height: 26px; padding: 0; border-radius: 13px; font-weight: bold; border: none;
  background: rgba(0, 0, 0, 0.6); color: white; box-shadow: none; }
.pictures-add label { background: none; color: white; }
.pictures-add:hover { background: @theme_selected_bg_color; }
.pictures-place { padding: 12px 14px; }
"""


class Window(window_parts.Parts):
    """over: the window this belongs to. If there is no image, that one wants the picture itself"""

    def __init__(self, image=None, over=None):
        super().__init__(PROC_NAME)
        Gtk = self.Gtk
        self.image = image if image and image.is_valid() else None
        self.asks = over is not None and self.image is None
        self.picked = None                          # (path, name), for the window that asked
        self.kind = 'photo'
        self.chosen, self.count, self.shown = None, COUNT, set()
        self.last = None                            # (words, language) of the last search
        self.files = {}                             # {id: the file for a drag, maybe on its way}
        self.pool = concurrent.futures.ThreadPoolExecutor(2)
        self.job = self.asked = 0                   # only what was asked last counts
        self.window = self._new_window(_("Free pictures"), PROC_NAME, 1000, 720, over)
        self.window.connect('destroy', self._on_destroy)
        self._add_style()
        whole = self._box(False, 0)
        self.sources = self._box(spacing=12, margin=14)
        back = self._box(margin=14)
        back.pack_start(self._scrolled(self.sources), True, True, 0)
        line = self._box(False)
        line.pack_end(self._button(_("_Back to the Pictures"), self._show_pictures, True), False, False, 0)
        back.pack_start(line, False, False, 0)
        self.where = self._box(spacing=12, margin=20)
        self.pages = Gtk.Stack()
        self.pages.add_named(whole, 'pictures')
        self.pages.add_named(back, 'sources')
        self.pages.add_named(self._scrolled(self.where), 'where')
        self.window.add(self.pages)

        whole.pack_start(self._make_side(), False, False, 0)
        page = self._box(spacing=10, margin=14)
        whole.pack_start(page, True, True, 0)
        line = self._box(False)
        self.query = Gtk.SearchEntry(hexpand=True, placeholder_text=_("What are you looking for?"))
        self.query.connect('activate', lambda _entry: self._typed())
        line.pack_start(self.query, True, True, 0)
        line.pack_start(self._button(_("Searc_h"), self._typed), False, False, 0)
        page.pack_start(line, False, False, 0)
        self.more = self._label('', 'pictures-notice')
        self.more.set_markup('%s <a href="pixabay">%s</a>' % tuple(GLib.markup_escape_text(text) for text in (
            _("Many more photos are there when you connect Pixabay. It is free."), _("Connect Pixabay"))))
        self.more.set_track_visited_links(False)
        self.more.connect('activate-link', lambda _label, name: self._show_sources(name) or True)
        page.pack_start(self.more, False, False, 0)

        self.cards = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=10, min_children_per_line=3,
                                 homogeneous=True, valign=Gtk.Align.START)
        self.first = None                           # the button the others are grouped with
        self.next = self._button(_("Show More Pictures"), self._show_next, halign=Gtk.Align.CENTER, margin=10,
                                 no_show_all=True)
        cards = self._box()
        cards.pack_start(self.cards, False, False, 0)
        cards.pack_start(self.next, False, False, 0)
        self.hint = self._label(_("Click a topic on the left, or type what you are looking for."), 'create-dim', xalign=0.5,
                                justify=Gtk.Justification.CENTER)
        self.spinner = Gtk.Spinner(halign=Gtk.Align.CENTER, width_request=32, height_request=32)
        waiting = self._box(spacing=12, valign=Gtk.Align.CENTER)
        waiting.pack_start(self.spinner, False, False, 0)
        waiting.pack_start(self.hint, False, False, 0)
        self.stack = Gtk.Stack(vexpand=True)
        self.stack.add_named(waiting, 'hint')
        self.stack.add_named(self._scrolled(cards), 'cards')
        page.pack_start(self.stack, True, True, 0)

        self.note = self._label(_("Free to use, also on posters you print. Only your search words go to the internet.") if self.asks else
                                _("Free to use, also on posters you print. You can also drag a picture onto your page or "
                                  "into the Layers panel."),
                                'create-dim')
        page.pack_start(self.note, False, False, 0)
        line = self._box(False, 8)
        self.stay = Gtk.CheckButton(label=_("_Keep open"), use_underline=True, active=os.path.exists(self._stay_file()),
                                    tooltip_text=_("This window stays open after a picture was used"))
        self.stay.connect('toggled', self._on_stay)
        if not self.asks:
            line.pack_start(self.stay, False, False, 0)
        line.pack_start(self._box(), True, True, 0)
        line.pack_start(self._button(_("_Close"), self.window.destroy), False, False, 0)
        self.main = self._button(_("_Use This Picture") if self.asks else _("_Add to Layers") if self.image else
                                 _("_Open This Picture"), self._use, True, sensitive=False)
        line.pack_start(self.main, False, False, 0)
        page.pack_start(line, False, False, 0)
        self._show_topics()
        self.window.show_all()
        self._show_more()
        self.query.grab_focus()

    def _add_style(self):
        provider = self.Gtk.CssProvider()
        provider.load_from_data(STYLE)
        self.Gtk.StyleContext.add_provider_for_screen(self.Gdk.Screen.get_default(), provider,
                                                      self.Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)

    def _make_side(self):
        """What there is, on the left. The topics of a kind are below it"""
        side = self._box(spacing=2, margin=10)
        first, self.topics = None, {}
        for kind, name, _topics in KINDS:
            if self.asks and kind not in FRAMES:
                continue
            button = self.Gtk.RadioButton.new_from_widget(first)
            first = first or button
            button.set_mode(False)
            button.set_relief(self.Gtk.ReliefStyle.NONE)
            button.get_style_context().add_class('create-choice')
            button.add(self._label(_(name), 'create-heading', wrap=False))
            button.get_child().set_xalign(0)        # the button has put it in the middle
            button.get_accessible().set_name(_(name))
            button.connect('toggled', lambda widget, kind=kind: self._set_kind(kind) if widget.get_active() else None)
            side.pack_start(button, False, False, 0)
            self.topics[kind] = self._box(spacing=0, margin_start=10, margin_bottom=6, no_show_all=True)
            side.pack_start(self.topics[kind], False, False, 0)
        scrolled = self._scrolled(side)
        scrolled.set_size_request(176, -1)
        column = self._box(spacing=0)
        column.get_style_context().add_class('pictures-side')
        column.pack_start(scrolled, True, True, 0)
        column.pack_start(self._button(_("_Sources…"), self._show_sources, relief=self.Gtk.ReliefStyle.NONE, margin=10),
                          False, False, 0)
        return column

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
        for kind, _name, topics in KINDS:
            box = self.topics.get(kind)
            if box is None:
                continue
            if kind == self.kind and not box.get_children():
                for title, words in topics:
                    def clicked(title=title, words=words):
                        self.query.set_text(_(title))
                        self._search(words, '')
                    button = self._button(_(title), clicked, relief=self.Gtk.ReliefStyle.NONE)
                    button.set_use_underline(False)
                    button.get_child().set_xalign(0)
                    button.show()
                    box.pack_start(button, False, False, 0)
            box.set_visible(kind == self.kind)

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

    def _show_next(self):
        self.count = min(MOST, self.count + COUNT)
        self._search(*self.last, True)

    def _search(self, words, language, further=False):
        """further: adds to those that are shown"""
        self.last = words, language
        if not further:
            self.count = COUNT
        count, before = self.count, len(self.shown) if further else 0
        kind, keys, folder = self.kind, design_jobs.picture_keys(), design_jobs.cache()
        if further:
            self.next.set_sensitive(False)
            self.next.set_label(_("Looking for pictures…"))
        else:
            self._pick(None)
            self.shown, self.first = set(), None
            for child in self.cards.get_children():
                child.destroy()
            self.next.hide()
            self._wait(_("Looking for pictures…"))
        self.asked += 1
        asked = self.asked

        def job():
            found = photo_sources.search(words, kind, count, folder, keys, language, museums=False)

            def show(picture):
                if asked == self.asked:
                    self._add_card(picture)
                return False
            photo_sources.fetch_small([picture for picture in found if picture['id'] not in self.shown], folder, lambda picture: GLib.idle_add(show, picture)
                                      if picture['small'] else None)
            return found

        def done(_found, error):
            self.spinner.stop()
            self.next.set_sensitive(True)
            self.next.set_label(_("Show More Pictures"))
            # it ends where a longer list has nothing new
            self.next.set_visible(len(self.shown) >= before + 4 and len(self.shown) >= COUNT // 2 and count < MOST)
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
        if picture['id'] in self.shown:
            return
        try:
            thumb = GdkPixbuf.Pixbuf.new_from_file_at_size(picture['small'], THUMB, THUMB)
        except GLib.Error:
            return
        self.shown.add(picture['id'])
        first = self.first is None
        button = self.Gtk.RadioButton.new_from_widget(self.first)
        self.first = self.first or button
        button.set_mode(False)
        button.set_relief(self.Gtk.ReliefStyle.NONE)
        button.get_style_context().add_class('create-choice')
        image = self.Gtk.Image.new_from_pixbuf(thumb)
        image.set_size_request(THUMB, THUMB)
        button.add(image)
        text = '%s\n%s' % (picture['title'], photo_sources.credit(picture))
        button.set_tooltip_text(text)
        button.get_accessible().set_name(text)
        if not self.asks:
            self._can_drag(button, picture, thumb)
        button.connect('clicked', lambda _button: self._pick(picture))
        button.connect('button-press-event', lambda _button, event:
                       (self._pick(picture), self._use()) and False if event.type == self.Gdk.EventType.DOUBLE_BUTTON_PRESS else False)
        plus = self._button('+', lambda: (button.set_active(True), self._pick(picture), self._use()),
                            halign=self.Gtk.Align.END, valign=self.Gtk.Align.START, margin=8)
        plus.set_tooltip_text(self.main.get_label().replace('_', ''))
        plus.get_accessible().set_name(plus.get_tooltip_text())
        plus.get_style_context().add_class('pictures-add')
        card = self.Gtk.Overlay()
        card.add(button)
        card.add_overlay(plus)
        self.cards.add(card)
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
        """Asks where it should go, if there is a choice"""
        if not self.chosen or not self.main.get_sensitive():
            return
        if self.asks or not self.image:
            self._get('new', None)
        elif not self.image.is_valid():
            self.image = None
            self.note.set_text(_("That image is closed. The picture can be opened as a new image."))
            self.main.set_label(_("_Open This Picture"))
        else:
            self._show_where()

    def _show_where(self):
        picture = self.chosen
        for child in self.where.get_children():
            child.destroy()
        self.where.pack_start(self._label(_("Where should the picture go?"), 'create-title'), False, False, 0)
        line = self._box(False, 20)
        self.where.pack_start(line, False, False, 0)
        try:
            thumb = GdkPixbuf.Pixbuf.new_from_file_at_size(picture['small'], 260, 260)
            line.pack_start(self.Gtk.Image(pixbuf=thumb, valign=self.Gtk.Align.START), False, False, 0)
        except GLib.Error:
            pass
        column = self._box(spacing=8)
        line.pack_start(column, True, True, 0)
        first = None
        for place, name, about, layer in places(self.image):
            button = self.Gtk.Button()
            button.get_style_context().add_class('pictures-place')
            inside = self._box(False, 12)
            shown = self.Gtk.Image.new_from_pixbuf(spot(self.image, place, layer))
            shown.set_size_request(64, -1)
            inside.pack_start(shown, False, False, 0)
            text = self._box(spacing=2, valign=self.Gtk.Align.CENTER)
            text.pack_start(self._label(name, 'create-heading'), False, False, 0)
            text.pack_start(self._label(about, 'create-dim'), False, False, 0)
            inside.pack_start(text, True, True, 0)
            button.add(inside)
            button.get_accessible().set_name(name)
            button.connect('clicked', lambda _button, place=place, layer=layer: self._get(place, layer))
            column.pack_start(button, False, False, 0)
            first = first or button
        line = self._box(False)
        line.pack_start(self._button(_("_Back to the Pictures"), self._show_pictures), False, False, 0)
        self.where.pack_start(line, False, False, 0)
        self.where.show_all()
        self.pages.set_visible_child_name('where')
        first.grab_focus()

    def _get(self, place, target):
        picture, kind = self.chosen, self.kind
        self._show_pictures()
        self.main.set_sensitive(False)
        self.note.set_text(_("Getting the picture in full size…"))
        name = picture['title'][:60] or _("Picture")

        def done(path, error):
            if not error:
                try:
                    if self.asks:
                        self.picked = path, name
                    elif place != 'new' and not (self.image.is_valid() and (target is None or target.is_valid())):
                        raise RuntimeError(_("The image has changed in the meantime. Try again."))
                    else:
                        add(self.image, path, name, kind, place, target)
                        Gimp.displays_flush()
                    if self.asks or not self.stay.get_active():
                        self.window.destroy()
                    else:
                        self.note.set_text(_("Opened as a new image.") if place == 'new' else _("Added to the layers."))
                        self.main.set_sensitive(True)
                    return
                except (GLib.Error, RuntimeError, TypeError) as problem:
                    error = problem
            self.note.set_text(_("This picture could not be downloaded. Try again, or choose another one.")
                               if isinstance(error, photo_sources.SourceError) else str(error))
            self.main.set_sensitive(True)
        self._work(lambda: photo_sources.fetch(picture, design_jobs.cache(), 'url'), done)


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
