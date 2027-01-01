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

"""What the windows of the templates share: their look, and small parts to build them from.

exports: Parts, CSS, CARD, language, belong
used_by: local-ai.py, ai_fill.py, create_ai.py, picture_window.py, background_window.py, templates.py, easy_edit.py
rules:   GTK is only loaded with a window, the procedures also run without a display.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import os

import gi
gi.require_version('Gimp', '3.0')
from gi.repository import GdkPixbuf, Gimp, Gio, GLib

def N_(message): return message
def _(message): return GLib.dgettext(None, message)

HERE = os.path.dirname(os.path.abspath(__file__))
CARD = 128

CSS = b"""
.create-heading { font-weight: bold; }
.create-title { font-size: 150%; font-weight: bold; }
.create-drop { border: 2px dashed alpha(currentColor, 0.35); border-radius: 8px; padding: 10px; }
.create-drop-here { border-color: @theme_selected_bg_color; background: alpha(@theme_selected_bg_color, 0.2); }
.create-drop button { border: none; background: none; box-shadow: none; }
.create-remove, .create-drop .create-remove { padding: 1px; min-width: 18px; min-height: 18px; margin: 3px;
  background: rgba(0, 0, 0, 0.65); color: white; border-radius: 10px; }
.create-missing { border: 2px solid @theme_selected_bg_color; border-radius: 6px; }
.create-card { border: 1px solid alpha(currentColor, 0.2); border-radius: 8px; padding: 16px; }
.create-dim { opacity: 0.7; }
.create-choice { padding: 6px; border-radius: 8px; }
.create-choice:checked { background: @theme_selected_bg_color; color: @theme_selected_fg_color; }
.create-choice box, .create-choice label { background: none; }
.create-choice:checked label { color: @theme_selected_fg_color; }
.create-here { background: alpha(@theme_selected_bg_color, 0.25); border-radius: 6px; }
.create-surprise { font-size: 260%; }
"""


def language():
    """Of the program, like "ro"."""
    return GLib.get_language_names()[0][:2].lower()


def belong(window):
    """To the main window: it stays above it, and the taskbar has one entry for the program, not one for each window.
    Call this before the window is shown."""
    from gi.repository import Gdk, GimpUi
    if Gimp.progress_get_window_handle():           # without a main window it would be hard to find again
        GimpUi.window_set_transient(window)         # comes after the window, when the taskbar has already looked
        window.set_type_hint(Gdk.WindowTypeHint.NORMAL)     # for a dialog without a parent it ignores the next line
        window.set_skip_taskbar_hint(True)


def open_address(address):
    """In the browser or the file manager. These need their own libraries, not the ones of our package"""
    context = Gio.AppLaunchContext()
    for variable in ('LD_PRELOAD', 'GIO_MODULE_DIR', 'GTK_PATH', 'GTK_IM_MODULE_FILE', 'GI_TYPELIB_PATH',
                     'GDK_PIXBUF_MODULEDIR', 'GDK_PIXBUF_MODULE_FILE') if os.environ.get('APPDIR') else ():
        context.unsetenv(variable)
    Gio.AppInfo.launch_default_for_uri(address, context)


class Parts:
    filling = False         # True while a window sets its own buttons, nobody clicked them
    stays_above = False     # True if the window is kept above the others

    def __init__(self, name):
        gi.require_version('GimpUi', '3.0')
        gi.require_version('Gtk', '3.0')
        gi.require_version('Gdk', '3.0')
        from gi.repository import Gdk, GimpUi, Gtk
        self.Gtk, self.Gdk = Gtk, Gdk
        GimpUi.init(name)
        provider = Gtk.CssProvider()
        provider.load_from_data(CSS)
        Gtk.StyleContext.add_provider_for_screen(Gdk.Screen.get_default(), provider,
                                                 Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)

    def _new_window(self, title, role, width, height, over=None):
        """Closes with Escape, and ends the plug-in. over: the window it belongs to, else the main one"""
        window = self.Gtk.Window(title=title)
        window.set_role(role)
        if over:
            window.set_type_hint(self.Gdk.WindowTypeHint.DIALOG)
            window.set_transient_for(over)
            window.set_modal(True)
        else:
            belong(window)
        area = self.Gdk.Display.get_default().get_monitor_at_point(0, 0).get_workarea()
        window.set_default_size(min(width, max(area.width - 40, 300)), min(height, max(area.height - 60, 300)))
        window.connect('destroy', lambda _window: self.Gtk.main_quit())
        window.connect('key-press-event', lambda _window, event:
                       window.close() or True if event.keyval == self.Gdk.KEY_Escape else False)
        return window

    def _choose_picture(self, title, window, many=False, kind='last'):
        """The path of a picture file or None, or with many a list of them. It opens in the folder of the last one
        of this kind: a logo is usually not where the photos are."""
        Gtk = self.Gtk
        dialog = Gtk.FileChooserNative.new(title, window, Gtk.FileChooserAction.OPEN, None, None)
        dialog.set_select_multiple(many)
        above = self.stays_above
        if above:                                   # it would be over the files, and keep the keyboard
            window.set_keep_above(False)
        remember = os.path.join(Gimp.directory(), 'local-ai', kind + '-folder.txt')
        try:
            with open(remember, encoding='utf-8') as file:
                folder = file.read()
        except (OSError, UnicodeDecodeError):
            folder = ''
        folder = folder if os.path.isdir(folder) else (
            GLib.get_user_special_dir(GLib.UserDirectory.DIRECTORY_PICTURES) or GLib.get_home_dir())
        if folder:
            dialog.set_current_folder(folder)
        pictures = Gtk.FileFilter()
        pictures.set_name(_("Pictures"))
        pictures.add_mime_type('image/*')
        dialog.add_filter(pictures)
        paths = dialog.get_filenames() if dialog.run() == Gtk.ResponseType.ACCEPT else []
        dialog.destroy()
        if above:
            window.set_keep_above(True)
        if paths:
            try:
                os.makedirs(os.path.dirname(remember), exist_ok=True)
                with open(remember, 'w', encoding='utf-8') as file:
                    file.write(os.path.dirname(paths[0]))
            except OSError:
                pass                                # then it opens in the usual folder
        return paths if many else paths[0] if paths else None

    def _slider(self, title, least, most, value, changed, rainbow=None):
        """A slider with its name above. changed(value) comes when the hand rests for a moment.
        rainbow: function (value) -> the color to show at this place, as #rrggbb"""
        Gtk = self.Gtk
        box = self._box(spacing=0)
        box.pack_start(self._label(title, wrap=False), False, False, 0)
        if rainbow:
            box.pack_start(self._rainbow(rainbow, least, most), False, False, 0)
        scale = Gtk.Scale.new_with_range(Gtk.Orientation.HORIZONTAL, least, most, (most - least) / 200)
        scale.set_draw_value(False)
        scale.set_value(value)
        scale.get_accessible().set_name(title)
        waiting = [0]

        def later():
            waiting[0] = 0
            changed(scale.get_value())
            return False

        def moved(_scale):
            if not self.filling:
                if waiting[0]:
                    GLib.source_remove(waiting[0])
                waiting[0] = GLib.timeout_add(120, later)

        scale.connect('value-changed', moved)
        scale.connect('destroy', lambda _scale: GLib.source_remove(waiting[0]) if waiting[0] else None)
        box.pack_start(scale, False, False, 0)
        return box, scale

    def _rainbow(self, color_at, least, most):
        """What the slider below would do to a color"""
        area = self.Gtk.DrawingArea(height_request=14, margin_start=11, margin_end=11)

        def draw(widget, cr):
            width, height = widget.get_allocated_width(), widget.get_allocated_height()
            for x in range(0, width, 3):
                color = color_at(least + (most - least) * x / max(1, width - 1))
                cr.set_source_rgb(*[int(color[i:i + 2], 16) / 255 for i in (1, 3, 5)])
                cr.rectangle(x, 0, min(3, width - x), height)
                cr.fill()
        area.connect('draw', draw)
        return area

    # ---- Small parts --------------------------------------------------------

    def _box(self, vertical=True, spacing=6, **more):
        orientation = self.Gtk.Orientation.VERTICAL if vertical else self.Gtk.Orientation.HORIZONTAL
        return self.Gtk.Box(orientation=orientation, spacing=spacing, **more)

    def _label(self, text, style=None, wrap=True, **more):
        label = self.Gtk.Label(label=text, xalign=more.pop('xalign', 0), wrap=wrap, **more)
        if wrap:
            label.set_max_width_chars(60)
        if style:
            label.get_style_context().add_class(style)
        return label

    def _button(self, text, action, main=False, **more):
        button = self.Gtk.Button(label=text, use_underline=True, **more)
        button.connect('clicked', lambda _button: action())
        if main:
            button.get_style_context().add_class('suggested-action')
        return button

    def _scrolled(self, child, sideways=False):
        never, automatic = self.Gtk.PolicyType.NEVER, self.Gtk.PolicyType.AUTOMATIC
        scrolled = self.Gtk.ScrolledWindow(hscrollbar_policy=automatic if sideways else never,
                                           vscrollbar_policy=never if sideways else automatic)
        scrolled.add(child)
        return scrolled

    def _choices(self, entries, make, chosen, action, box=None):
        """Buttons of which one is pressed. Returns (box, {id: button})"""
        box = box or self._box(False)
        buttons, first = {}, None
        for entry in entries:
            button = self.Gtk.RadioButton.new_from_widget(first)
            first = first or button
            button.set_mode(False)
            button.set_relief(self.Gtk.ReliefStyle.NONE)
            button.get_style_context().add_class('create-choice')
            button.add(make(entry))
            button.get_accessible().set_name(_(entry[1]))
            button.set_active(entry[0] == chosen)
            button.connect('toggled', lambda widget, name=entry[0]:
                           action(name) if widget.get_active() and not self.filling else None)
            buttons[entry[0]] = button
            box.add(button)
        return box, buttons

    def _layout_card(self, entry, size=CARD):
        box = self._box(spacing=4)
        path = os.path.join(HERE, 'layouts', entry[0] + '.png')
        if entry[0] == '':
            picture = self._label('✦', 'create-surprise', False, xalign=0.5)
            picture.set_size_request(round(size / 1.414), size)
        elif os.path.isfile(path):
            picture = self.Gtk.Image.new_from_pixbuf(GdkPixbuf.Pixbuf.new_from_file_at_size(path, size, size))
        else:
            picture = self.Gtk.Image.new_from_icon_name('image-x-generic', self.Gtk.IconSize.DIALOG)
        box.pack_start(picture, False, False, 0)
        box.pack_start(self._label(_(entry[1]), wrap=False, xalign=0.5), False, False, 0)
        return box

    def _swatch(self, entry):
        area = self.Gtk.DrawingArea(width_request=34, height_request=26, tooltip_text=_(entry[1]))

        def draw(_area, cr):
            for number, color in enumerate((entry[2], entry[5], entry[4])):
                cr.set_source_rgb(*[int(color[i:i + 2], 16) / 255 for i in (1, 3, 5)])
                cr.rectangle((0, 18, 26)[number], 0, 34, 26)
                cr.fill()
        area.connect('draw', draw)
        return area
