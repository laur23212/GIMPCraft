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

"""Create with AI: say what you need, and get a design that can be edited.

exports: PROC_NAME, create_procedure
used_by: local-ai.py, app/display/gimpdisplayshell-start.c (by the name of the procedure)
rules:   a person never has to know what a model or MCP is. Every step shows what happens and can be
         stopped. Without any AI everything still works, with the words typed by hand.
         GIMP and GTK only on the main thread, the model and the internet only on the worker thread.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import base64
import importlib.util
import json
import os
import queue
import re
import sys
import threading

import gi
gi.require_version('Gimp', '3.0')
from gi.repository import GdkPixbuf, Gimp, Gio, GLib, GObject

import design_ai
import design_builder
import design_jobs
import design_layouts as dl
import design_occasions as occasions
import local_downloads
import photo_sources
import qwen_engine

def N_(message): return message
def _(message): return GLib.dgettext(None, message)

PROC_NAME = 'python-fu-create-with-ai'
HERE = os.path.dirname(os.path.abspath(__file__))
PREVIEW, THUMB, CARD = 900, 84, 128
MOST_PICTURES = 9

CSS = b"""
.create-heading { font-weight: bold; }
.create-title { font-size: 150%; font-weight: bold; }
.create-drop { border: 2px dashed alpha(currentColor, 0.35); border-radius: 8px; padding: 10px; }
.create-drop-here { border-color: @theme_selected_bg_color; background: alpha(@theme_selected_bg_color, 0.2); }
.create-drop button { border: none; background: none; box-shadow: none; }
.create-remove, .create-drop .create-remove { padding: 1px; min-width: 18px; min-height: 18px; margin: 3px;
  background: rgba(0, 0, 0, 0.65); color: white; border-radius: 10px; }
.create-card { border: 1px solid alpha(currentColor, 0.2); border-radius: 8px; padding: 16px; }
.create-dim { opacity: 0.7; }
.create-choice { padding: 6px; border-radius: 8px; }
.create-choice:checked { background: @theme_selected_bg_color; color: @theme_selected_fg_color; }
.create-choice box, .create-choice label { background: none; }
.create-choice:checked label { color: @theme_selected_fg_color; }
.create-surprise { font-size: 260%; }
"""

EXAMPLES = N_("For example: a poster for the launch of the book “Moths” by Anna Field, on Thursday, March 4, "
              "at 6 pm in the city library. Free entry.")


class Window:
    def __init__(self):
        gi.require_version('GimpUi', '3.0')
        gi.require_version('Gtk', '3.0')
        gi.require_version('Gdk', '3.0')
        from gi.repository import Gdk, GimpUi, Gtk
        self.Gtk, self.Gdk = Gtk, Gdk
        GimpUi.init(PROC_NAME)
        provider = Gtk.CssProvider()
        provider.load_from_data(CSS)
        Gtk.StyleContext.add_provider_for_screen(Gdk.Screen.get_default(), provider,
                                                 Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)

        self.own_dir = os.path.join(Gimp.directory(), 'local-ai')
        self.runner = qwen_engine.Runner(self.own_dir)
        self.model, self.needed, self.vram = None, None, 0
        self.settings = self._load_settings()
        self.own, self.references = [], []          # paths
        self.found = []                             # photo_sources.Picture
        self.chosen = []                            # paths and pictures that are in the design, in order
        self.design, self.seen, self.brief = None, [], ''
        self.redraw_id = self.poll_id = 0
        self.bridge = None
        self.closed = self.filling = False
        self.job = 0                                # a stopped one must not answer later
        self.jobs = queue.Queue()
        threading.Thread(target=self._work, daemon=True).start()

        self.window = Gtk.Window(title=_("Create with AI"))
        self.window.set_role(PROC_NAME)
        area = Gdk.Display.get_default().get_monitor_at_point(0, 0).get_workarea()
        self.window.set_default_size(min(940, area.width - 40), min(760, area.height - 60))
        self.window.connect('destroy', self._on_destroy)
        self.window.connect('key-press-event', self._on_key)
        self.stack = Gtk.Stack(transition_type=Gtk.StackTransitionType.CROSSFADE)
        self.window.add(self.stack)
        for name, build in (('ask', self._build_ask), ('work', self._build_work), ('result', self._build_result),
                            ('ai', self._build_ai), ('assistant', self._build_assistant)):
            self.stack.add_named(build(), name)
        self.window.show_all()
        self._show('ask')
        self._update_ask()
        self._look_for_ai()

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

    def _drop_box(self, title, hint, files, changed):
        """A box for files: drop them on it, or click it"""
        Gtk, Gdk = self.Gtk, self.Gdk
        outside = self._box(spacing=4)
        outside.pack_start(self._label(title, 'create-heading'), False, False, 0)
        box = Gtk.EventBox()
        inside = self._box(height_request=78)
        inside.get_style_context().add_class('create-drop')
        box.add(inside)
        flow = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=9, no_show_all=True,
                           row_spacing=4, column_spacing=4)
        inside.pack_start(flow, False, False, 0)
        button = Gtk.Button(relief=Gtk.ReliefStyle.NONE)
        line = self._box(False, 8, halign=Gtk.Align.CENTER)
        line.add(Gtk.Image.new_from_icon_name('list-add-symbolic', Gtk.IconSize.BUTTON))
        line.add(self._label(hint, 'create-dim', max_width_chars=34))
        button.add(line)
        inside.pack_start(button, True, True, 0)
        outside.pack_start(box, True, True, 0)

        def add(paths):
            for path in paths:
                if path and path not in files and len(files) < MOST_PICTURES:
                    try:
                        thumb = self._thumb(path)
                    except (GLib.Error, OSError, RuntimeError):
                        self._say(_("“%s” cannot be opened as a picture.") % os.path.basename(path))
                        continue
                    files.append(path)
                    self._add_thumb(flow, thumb, path, files, changed)
            flow.set_visible(bool(files))
            changed()

        def choose(_button):
            dialog = Gtk.FileChooserNative.new(title, self.window, Gtk.FileChooserAction.OPEN, None, None)
            dialog.set_select_multiple(True)
            pictures = Gtk.FileFilter()
            pictures.set_name(_("Pictures"))
            pictures.add_mime_type('image/*')
            dialog.add_filter(pictures)
            if dialog.run() == Gtk.ResponseType.ACCEPT:
                add(dialog.get_filenames())
            dialog.destroy()

        def dropped(_box, context, _x, _y, data, _info, time):
            add([Gio.File.new_for_uri(uri).get_path() for uri in data.get_uris()])
            Gtk.drag_finish(context, True, False, time)

        button.connect('clicked', choose)
        def highlight(on):
            context = inside.get_style_context()
            (context.add_class if on else context.remove_class)('create-drop-here')

        for widget in (box, button):
            widget.connect('drag-motion', lambda *_args: highlight(True))
            widget.connect('drag-leave', lambda *_args: highlight(False))
            widget.drag_dest_set(Gtk.DestDefaults.ALL, [], Gdk.DragAction.COPY)
            widget.drag_dest_add_uri_targets()
            widget.connect('drag-data-received', dropped)
        outside.add_files = add
        return outside

    def _add_thumb(self, flow, thumb, path, files, changed):
        Gtk = self.Gtk
        overlay = Gtk.Overlay(tooltip_text=os.path.basename(path))
        overlay.add(Gtk.Image.new_from_pixbuf(thumb))
        remove = Gtk.Button.new_from_icon_name('window-close-symbolic', Gtk.IconSize.MENU)
        remove.get_style_context().add_class('create-remove')
        remove.set_halign(Gtk.Align.END)
        remove.set_valign(Gtk.Align.START)
        remove.set_tooltip_text(_("Remove"))
        overlay.add_overlay(remove)
        overlay.show_all()
        flow.add(overlay)

        def clicked(_button):
            files.remove(path)
            flow.remove(overlay.get_parent())
            flow.set_visible(bool(files))
            changed()
        remove.connect('clicked', clicked)

    def _thumb(self, path, size=THUMB):
        """A square one"""
        file = design_builder.readable_file(path, design_jobs.cache())
        whole = GdkPixbuf.Pixbuf.new_from_file_at_scale(file, size * 3, size * 3, True)
        whole = whole.apply_embedded_orientation() or whole
        side = min(whole.get_width(), whole.get_height())
        square = whole.new_subpixbuf((whole.get_width() - side) // 2, (whole.get_height() - side) // 2, side, side)
        return square.scale_simple(size, size, GdkPixbuf.InterpType.BILINEAR)

    def _say(self, text):
        """In the line at the bottom of the page. '' takes it away."""
        for label in (self.ask_note, self.result_note):
            label.set_text(text)

    def _show(self, page):
        self.stack.set_visible_child_name(page)
        if page == 'ask':
            self.text.grab_focus()

    # ---- Page: what do you want to make? ------------------------------------

    def _build_ask(self):
        Gtk = self.Gtk
        page = self._box(spacing=12, border_width=18)
        inside = self._box(spacing=14)
        page.pack_start(self._scrolled(inside), True, True, 0)

        inside.pack_start(self._label(_("What would you like to make?"), 'create-title'), False, False, 0)
        flow = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=6, homogeneous=False)
        _box, self.formats = self._choices(
            dl.FORMATS, lambda entry: self._format_card(entry), self.settings.get('format', 'poster'),
            lambda name: self._save_setting('format', name), flow)
        inside.pack_start(flow, False, False, 0)

        overlay = Gtk.Overlay()
        frame = Gtk.Frame()
        self.text = Gtk.TextView(wrap_mode=Gtk.WrapMode.WORD_CHAR, left_margin=10, right_margin=10, top_margin=8,
                                 bottom_margin=8, height_request=84, accepts_tab=False)
        frame.add(self.text)
        overlay.add(frame)
        hint = self._label(_(EXAMPLES), 'create-dim', xalign=0, yalign=0, margin=10)
        hint.set_max_width_chars(-1)
        overlay.add_overlay(hint)
        overlay.set_overlay_pass_through(hint, True)
        buffer = self.text.get_buffer()

        def typed(_buffer):
            hint.set_visible(buffer.get_char_count() == 0)
            if not self.occasion_chosen:            # what they write says what it is for
                self._show_occasion(occasions.recognize(self._brief_text()) or '')
            self._update_ask()
        buffer.connect('changed', typed)
        self.text.get_accessible().set_name(_("What would you like to make?"))
        # Files that are dropped on the text are meant as pictures
        inside.pack_start(overlay, False, False, 0)

        row = self._box(False, 14, homogeneous=True)
        self.own_box = self._drop_box(_("Your pictures"), _("Drop photos here, or click to choose"), self.own,
                                      self._update_ask)
        self.reference_box = self._drop_box(_("Something you like the look of"),
                                            _("Drop a poster or a card here. Its colors are used"), self.references,
                                            self._update_ask)
        row.pack_start(self.own_box, True, True, 0)
        row.pack_start(self.reference_box, True, True, 0)
        inside.pack_start(row, False, False, 0)

        inside.pack_start(self._label(_("How should it look?"), 'create-heading'), False, False, 0)
        self.look, self.occasion, self.occasion_chosen = '', '', False
        kinds = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=10, homogeneous=False)
        _box, self.occasions = self._choices((('', N_("Everything")),) + occasions.OCCASIONS,
                                             lambda entry: self._label(_(entry[1]), wrap=False), '',
                                             self._choose_occasion, kinds)
        inside.pack_start(kinds, False, False, 0)
        cards, self.looks = self._choices((('', N_("Surprise me")),) + dl.LAYOUTS, self._layout_card, '',
                                          lambda name: setattr(self, 'look', name))
        inside.pack_start(self._scrolled(cards, True), False, False, 0)

        self.ask_note = self._label('', max_width_chars=80)
        page.pack_start(self.ask_note, False, False, 0)
        bottom = self._box(False, 8)
        self.ai_label = self._label('', 'create-dim', wrap=False)
        self.ai_label.set_ellipsize(3)
        bottom.pack_start(self.ai_label, False, True, 0)
        self.ai_button = self._button(_("C_hange"), lambda: self._open_ai(False), relief=Gtk.ReliefStyle.NONE)
        bottom.pack_start(self.ai_button, False, False, 0)
        self.create_button = self._button(_("_Create"), self._create, True)
        self.create_button.set_size_request(140, 40)
        bottom.pack_end(self.create_button, False, False, 0)
        page.pack_start(bottom, False, False, 0)
        return page

    def _format_card(self, entry):
        box = self._box(False, 8, margin=2)
        area = self.Gtk.DrawingArea(width_request=26, height_request=26)
        scale = 24 / max(entry[2], entry[3])

        def draw(widget, cr):
            color = widget.get_style_context().get_color(widget.get_state_flags())
            self.Gdk.cairo_set_source_rgba(cr, color)
            width, height = round(entry[2] * scale), round(entry[3] * scale)
            cr.set_line_width(2)
            cr.rectangle((26 - width) / 2 + 1, (26 - height) / 2 + 1, width - 2, height - 2)
            cr.stroke()
        area.connect('draw', draw)
        box.add(area)
        box.add(self._label(_(entry[1]), wrap=False))
        return box

    def _brief_text(self):
        buffer = self.text.get_buffer()
        return buffer.get_text(buffer.get_start_iter(), buffer.get_end_iter(), False).strip()

    def _form(self):
        return next(name for name, button in self.formats.items() if button.get_active())

    def _choose_occasion(self, name):
        self.occasion_chosen = True
        self._show_occasion(name)

    def _made(self):
        """The ids of the looks that were made for the occasion"""
        return next((entry[2] for entry in occasions.OCCASIONS if entry[0] == self.occasion), ())

    def _show_occasion(self, name):
        """Only the looks that were made for it"""
        if name == self.occasion:
            return
        self.occasion = name
        self.filling = True
        self.occasions[name].set_active(True)
        self.filling = False
        made = self._made()
        for look, button in self.looks.items():
            button.set_visible(not made or not look or look in made)
        if made and self.look not in made:
            self.looks[''].set_active(True)

    def _update_ask(self):
        if self.stack.get_visible_child_name() == 'ask':
            self._say('')
        self.create_button.set_sensitive(bool(self._brief_text() or self.own))

    # ---- Which AI -----------------------------------------------------------

    def _load_settings(self):
        try:
            with open(os.path.join(design_jobs.folder(), 'settings.json'), encoding='utf-8') as file:
                settings = json.load(file)
            return settings if isinstance(settings, dict) else {}
        except (OSError, ValueError):
            return {}

    def _save_setting(self, name, value):
        self.settings[name] = value
        try:
            os.makedirs(design_jobs.folder(), exist_ok=True)
            with open(os.path.join(design_jobs.folder(), 'settings.json'), 'w', encoding='utf-8') as file:
                json.dump(self.settings, file)
        except OSError:
            pass

    def _look_for_ai(self):
        def job():
            needed = local_downloads.status(self.own_dir, 'chat')[0]
            vram = qwen_engine.vram_gb()
            saved = ''
            try:
                with open(os.path.join(self.own_dir, 'settings.json'), encoding='utf-8') as file:
                    saved = json.load(file).get('model', '')        # the one chosen in Local AI
            except (OSError, ValueError, AttributeError):
                pass
            return needed, vram, qwen_engine.pick_model(local_downloads.chat_models(self.own_dir), saved, vram)

        def done(result):
            self.needed, self.vram, self.model = result
            self.runner.use_vision = self.vram >= 4
            self._show_ai()
        self._run(job, done, self._show_ai)
        self.ai_label.set_text(_("Looking for an AI on this computer…"))
        self.ai_button.hide()

    def _local_ready(self):
        return self.model is not None and self.needed == 0

    def _show_ai(self, _error=None):
        choice = self.settings.get('ai')
        if choice == 'assistant':
            text = _("Your AI assistant makes the design")
        elif choice == 'none':
            text = _("Without AI")
        elif self._local_ready():
            text = _("The AI on this computer makes the design")
        else:
            text = _("No AI yet. You can choose one in the next step")
        self.ai_label.set_text(text)
        self.ai_button.show()

    def _build_ai(self):
        Gtk = self.Gtk
        page = self._box(spacing=14, border_width=24, valign=Gtk.Align.CENTER, halign=Gtk.Align.CENTER)
        page.pack_start(self._label(_("Who should design it?"), 'create-title'), False, False, 0)

        def card(title, text, button):
            box = self._box(spacing=8)
            box.get_style_context().add_class('create-card')
            box.pack_start(self._label(title, 'create-heading'), False, False, 0)
            box.pack_start(text, True, True, 0)
            box.pack_end(button, False, False, 0)
            return box

        row = self._box(False, 14, homogeneous=True)
        self.local_text = self._label('', max_width_chars=34)
        self.local_button = self._button('', self._choose_local, True)
        local = card(_("The AI on this computer"), self.local_text, self.local_button)
        self.local_progress = Gtk.ProgressBar(no_show_all=True, show_text=True)
        local.pack_end(self.local_progress, False, False, 0)
        row.pack_start(local, True, True, 0)
        row.pack_start(card(
            _("Claude, or another assistant you use"),
            self._label(_("It knows more about design and can look at your pictures. It works with your own account, "
                          "and it gets your text and your pictures."), max_width_chars=34),
            self._button(_("C_onnect"), self._open_assistant)), True, True, 0)
        page.pack_start(row, False, False, 0)
        page.pack_start(self._button(_("_No AI, I fill it in myself"), self._choose_none,
                                     relief=Gtk.ReliefStyle.NONE), False, False, 0)
        self.ai_note = self._label('')
        page.pack_start(self.ai_note, False, False, 0)
        page.pack_start(self._button(_("_Back"), self._leave_ai, halign=Gtk.Align.START), False, False, 0)
        return page

    def _open_ai(self, then_create):
        self.then_create = then_create
        self.ai_note.set_text('')
        self.local_progress.hide()
        self.local_button.set_sensitive(True)
        text = _("Free and private: it runs on this computer and your pictures stay here. It writes the words and "
                 "chooses the photos and the look. Only the search words for photos go to the internet.")
        if self._local_ready():
            self.local_button.set_label(_("_Use It"))
        else:
            size = (self.needed or 1000 * (qwen_engine.DEFAULT_MODEL_GB + local_downloads.ENGINE_GB)) / 1000
            text += '\n\n' + _("It has to be downloaded once: %.1f GB.") % size
            self.local_button.set_label(_("_Download"))
        self.local_text.set_text(text)
        self._show('ai')

    def _leave_ai(self):
        self._stop()
        self._show('ask')

    def _choose_none(self):
        self._stop()
        self._save_setting('ai', 'none')
        self._show_ai()
        self._show('ask')
        if self.then_create:
            self._create()

    def _choose_local(self):
        if self._local_ready():
            self._save_setting('ai', 'local')
            self._show_ai()
            self._show('ask')
            if self.then_create:
                self._create()
            return

        def report(fraction):
            GLib.idle_add(show, fraction)

        def show(fraction):
            if job == self.job:
                self.local_progress.set_fraction(fraction)
                self.local_progress.set_text(_("Downloading… %d%%") % (fraction * 100))

        def failed(error):
            self.local_progress.hide()
            self.local_button.set_sensitive(True)
            self.ai_note.set_text(error)

        def done(_result):
            def ready(result):
                self.needed, self.model = result
                if self._local_ready():
                    self._choose_local()
                else:
                    failed(_("The download did not finish. Please try again."))
            self._run(lambda: (local_downloads.status(self.own_dir, 'chat')[0], qwen_engine.pick_model(
                local_downloads.chat_models(self.own_dir), '', self.vram)), ready, failed)

        self.ai_note.set_text(_("You can go back. What is already here is kept, and the download continues next time."))
        self.local_button.set_sensitive(False)
        self.local_progress.show()
        self._run(lambda job: local_downloads.install(self.own_dir, 'chat', report, lambda: job != self.job),
                  done, failed)
        job = self.job
        show(0)

    # ---- Page: an assistant makes it ----------------------------------------

    def _build_assistant(self):
        Gtk = self.Gtk
        inside = self._box(spacing=12, border_width=24, halign=Gtk.Align.CENTER)
        inside.pack_start(self._label(_("Create with your AI assistant"), 'create-title'), False, False, 0)

        inside.pack_start(self._label(_("1. Connect it once"), 'create-heading'), False, False, 0)
        self.assistants = self._box()
        inside.pack_start(self.assistants, False, False, 0)
        other = Gtk.Expander(label=_("Another assistant"))
        box = self._box(margin_top=6)
        box.pack_start(self._label(_("Copy this text into the MCP settings of your assistant.")), False, False, 0)
        self.config_view = Gtk.TextView(editable=False, monospace=True, left_margin=6, top_margin=6, bottom_margin=6)
        frame = Gtk.Frame()
        frame.add(self.config_view)
        box.pack_start(frame, False, False, 0)
        box.pack_start(self._button(_("Co_py the Text"), lambda: self._copy(self.configuration),
                                    halign=Gtk.Align.START), False, False, 0)
        other.add(box)
        inside.pack_start(other, False, False, 0)

        inside.pack_start(self._label(_("2. Send it this message"), 'create-heading'), False, False, 0)
        row = self._box(False, 8)
        self.message = Gtk.Entry(editable=False, hexpand=True, text=_("Make the design I described in GIMPCraft."))
        row.pack_start(self.message, True, True, 0)
        row.pack_start(self._button(_("_Copy"), lambda: self._copy(self.message.get_text()), True), False, False, 0)
        inside.pack_start(row, False, False, 0)

        inside.pack_start(self._label(_("3. Watch it appear here"), 'create-heading'), False, False, 0)
        row = self._box(False, 8)
        self.wait_spinner = Gtk.Spinner()
        self.wait_label = self._label('')
        row.pack_start(self.wait_spinner, False, False, 0)
        row.pack_start(self.wait_label, True, True, 0)
        inside.pack_start(row, False, False, 0)
        inside.pack_start(self._label(_("While this is on, the assistant can change pictures and files and run "
                                        "programs on this computer with your rights. Only connect one you trust. "
                                        "Tools > AI Assistant (MCP) > Stop MCP Bridge ends it."), 'create-dim'),
                          False, False, 0)
        inside.pack_start(self._button(_("_Back"), self._leave_assistant, halign=Gtk.Align.START), False, False, 0)
        return self._scrolled(inside)

    def _connect_module(self):
        folder = os.path.join(os.path.dirname(HERE), 'gimp-agent-bridge')
        if folder not in sys.path:
            sys.path.append(folder)
        from gimp_agent_mcp import connect
        return connect

    def _open_assistant(self):
        self._stop()
        if not self._brief_text() and not self.own:
            self._save_setting('ai', 'assistant')
            self._show_ai()
            self._show('ask')
            self._say(_("Now describe what you want, then press Create."))
            return
        try:
            connect = self._connect_module()
            python = sys.executable
            if os.name == 'nt':
                python = os.path.join(Gimp.installation_directory(), 'bin', 'python.exe')   # pythonw has no input
            entry = connect.server_entry(Gimp.directory(), python)
            self.configuration = connect.configuration(entry)
        except (ImportError, OSError) as error:
            self.ai_note.set_text(str(error))
            self._show('ai')
            return
        self._save_setting('ai', 'assistant')
        self._show_ai()
        self.config_view.get_buffer().set_text(self.configuration)
        for child in self.assistants.get_children():
            child.destroy()
        for assistant in connect.assistants():
            self._add_assistant(assistant, entry)
        if not self.assistants.get_children():
            self.assistants.add(self._label(_("No assistant was found on this computer. Install the Claude app, or "
                                              "open “Another assistant” below.")))
        self.assistants.show_all()
        design_jobs.save_brief({'text': self._brief_text(), 'format': self._form(), 'layout': self.look or None,
                                'occasion': self.occasion or None,
                                'pictures': self.own, 'references': self.references})
        self._start_bridge()
        self.wait_label.set_text(_("Waiting for your assistant…"))
        self.wait_spinner.start()
        if not self.poll_id:
            self.poll_id = GLib.timeout_add(1000, self._poll)
        self._show('assistant')

    def _add_assistant(self, assistant, entry):
        row = self._box(False, 8)
        row.pack_start(self._label(assistant.name, wrap=False), False, False, 0)
        note = self._label('', 'create-dim')
        button = self.Gtk.Button()

        def show():
            connected = assistant.is_connected(entry)
            button.set_label(_("Connected") if connected else _("Connect"))
            button.set_sensitive(not connected)

        def clicked(_button):
            try:
                assistant.connect(entry)
                note.set_text(_("Now close %s completely and open it again.") % assistant.name)
            except (OSError, ValueError) as error:
                note.set_text(_("Its settings could not be changed: %s") % error)
            show()
        button.connect('clicked', clicked)
        show()
        row.pack_start(button, False, False, 0)
        row.pack_start(note, True, True, 0)
        self.assistants.add(row)

    def _start_bridge(self):
        """In this plug-in, which stays for it when the window is closed"""
        if self.bridge and self.bridge.loop.is_running():
            return
        path = os.path.join(os.path.dirname(HERE), 'gimp-agent-bridge', 'gimp-agent-bridge.py')
        spec = importlib.util.spec_from_file_location('gimp_agent_bridge', path)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        client = module._running_bridge()
        if client:
            client.close()                          # started from the menu, or from another window
            return
        self.bridge = module.open_bridge()

        def serve():
            self.bridge.loop.run()                  # inside the loop of GTK, until someone stops it
            module.close_bridge(self.bridge)
            self.bridge = None
            if self.closed:
                self.Gtk.main_quit()
            return False
        GLib.idle_add(serve)

    def _poll(self):
        state = design_jobs.read_brief().get('state')
        if state == 'working':
            self.wait_label.set_text(_("Your assistant is working on it…"))
        elif state == 'done':
            self.wait_label.set_text(_("Your design is open in GIMPCraft. You can ask your assistant for changes."))
            self.wait_spinner.stop()
            self.poll_id = 0
            return False
        return True

    def _leave_assistant(self):
        if self.poll_id:
            GLib.source_remove(self.poll_id)
            self.poll_id = 0
        self._show('ask')

    def _copy(self, text):
        clipboard = self.Gtk.Clipboard.get(self.Gdk.SELECTION_CLIPBOARD)
        clipboard.set_text(text, -1)
        clipboard.store()

    # ---- Page: working ------------------------------------------------------

    def _build_work(self):
        Gtk = self.Gtk
        page = self._box(spacing=16, valign=Gtk.Align.CENTER, halign=Gtk.Align.CENTER)
        self.spinner = Gtk.Spinner(width_request=48, height_request=48)
        page.pack_start(self.spinner, False, False, 0)
        self.work_label = self._label('', 'create-heading', xalign=0.5)
        page.pack_start(self.work_label, False, False, 0)
        page.pack_start(self._button(_("_Stop"), self._stop_work, halign=Gtk.Align.CENTER), False, False, 0)
        return page

    def _status(self, text):
        """From the worker thread"""
        job = self.job
        GLib.idle_add(lambda: self.work_label.set_text(text) if job == self.job else None)

    def _stop_work(self):
        self._stop()
        self._show('result' if self.design else 'ask')

    # ---- Making a design ----------------------------------------------------

    def _create(self):
        if not self._brief_text() and not self.own:
            return
        choice = self.settings.get('ai')
        if choice == 'assistant':
            self._open_assistant()
        elif choice == 'none':
            self._fill_in()
        elif self._local_ready():
            self.seen = []
            self._make(False)
        elif self.needed is None:
            self._look_for_ai()             # it was still looking, or stopped
            self._say(_("Looking for an AI on this computer. Please press Create again in a moment."))
        else:
            self._open_ai(True)

    def _fill_in(self):
        brief = self._brief_text()
        self.brief = brief
        self.found, self.chosen = [], list(self.own)
        self._open_result(design_ai.without_ai(brief, self._form(), self.look or None, len(self.own),
                                               self.occasion or None))
        self._say(_("Type your words, and search for a photo or add your own."))

    def _looks(self):
        """Small copies of their pictures, for a model that can see"""
        urls = []
        for path in (self.own[:2] + self.references[:1]):
            try:
                small = GdkPixbuf.Pixbuf.new_from_file_at_size(
                    design_builder.readable_file(path, design_jobs.cache()), 384, 384)
                ok, data = small.save_to_bufferv('png', [], [])
                if ok:
                    urls.append('data:image/png;base64,' + base64.b64encode(data).decode())
            except GLib.Error:
                continue
        return urls

    def _make(self, again):
        self.brief = brief = self._brief_text() or dl.find(dl.FORMATS, self._form())[1]
        form, look, own, seen = self._form(), None if again else self.look or None, list(self.own), list(self.seen)
        occasion = self.occasion or None
        looks = self._looks() if self.runner.use_vision and self.model.mmproj else []

        def job():
            self.runner.ensure(self.model, lambda _what: self._status(_("Waking up the AI…")))
            self._status(_("Thinking about your idea…"))
            design = design_ai.plan(self.runner.chat, brief, form, look, len(own), seen,
                                    looks if self.runner.can_see else (), again, occasion)
            found = []
            if not own:
                self._status(_("Looking for photos…"))
                try:
                    found = self._search(design['search'], design['kind'])
                    found = design_ai.order_pictures(self.runner.chat, brief, design, found)
                except photo_sources.SourceError:
                    pass                    # the design has a frame for a picture then
                if found:
                    self._status(_("Getting the photo…"))
                    self._get_large(found[0])
            self.runner.idle()
            return design, found

        def done(result):
            design, self.found = result
            self.seen.append(design['layout'])
            self.chosen = list(self.own) or self.found[:1]
            self._open_result(design)
            if not self.chosen:
                self._say(_("No photo was found. Search with other words, or add your own."))
            elif self.chosen == self.found[:1] and (self.occasion or occasions.recognize(brief)) == 'church':
                # Nobody but a person can tell whether it is the icon of that feast
                self._say(_("Please check that the icon is the right one. You can choose another under Picture."))

        def failed(error):
            self._show('result' if self.design else 'ask')
            self._say(error)

        self._run(job, done, failed)
        self.work_label.set_text(_("Waking up the AI…"))
        self.spinner.start()
        self._show('work')

    def _search(self, words, kind):
        """On the worker thread. With the small pictures, since they are shown next."""
        found = photo_sources.search(words, kind, 12, design_jobs.cache())

        def fetch(picture):
            try:
                picture['small'] = photo_sources.fetch(picture, design_jobs.cache())
            except photo_sources.SourceError:
                picture['small'] = None
        threads = [threading.Thread(target=fetch, args=(picture,), daemon=True) for picture in found]
        for thread in threads:
            thread.start()
        for thread in threads:
            thread.join()
        return [picture for picture in found if picture['small']]

    @staticmethod
    def _get_large(picture):
        """On the worker thread"""
        try:
            picture['large'] = photo_sources.fetch(picture, design_jobs.cache(), 'url')
        except photo_sources.SourceError:
            picture['large'] = picture['small']     # better a soft picture than none

    # ---- Page: the design ---------------------------------------------------

    def _build_result(self):
        Gtk = self.Gtk
        page = self._box(spacing=10, border_width=18)
        row = self._box(False, 18)
        page.pack_start(row, True, True, 0)

        self.preview = Gtk.DrawingArea(hexpand=True, vexpand=True, width_request=280)
        self.preview.connect('draw', self._draw_preview)
        self.pixbuf = None
        row.pack_start(self.preview, True, True, 0)

        tabs = Gtk.Stack(transition_type=Gtk.StackTransitionType.SLIDE_LEFT_RIGHT)
        switcher = Gtk.StackSwitcher(stack=tabs, homogeneous=True, halign=Gtk.Align.CENTER)
        column = self._box(spacing=12)
        column.pack_start(switcher, False, False, 0)
        column.pack_start(tabs, True, True, 0)
        column.set_size_request(430, -1)
        row.pack_start(column, False, True, 0)

        def tab(name, title):
            side = self._box(spacing=8, margin_end=12)
            tabs.add_titled(self._scrolled(side), name, title)
            return side
        self.tabs = tabs

        side = tab('words', _("Words"))
        grid = Gtk.Grid(row_spacing=6, column_spacing=8)
        self.fields = {}
        for number, (name, title, hint) in enumerate(dl.FIELDS):
            if name == 'details':
                field = Gtk.TextView(wrap_mode=Gtk.WrapMode.WORD_CHAR, height_request=64, left_margin=6,
                                     right_margin=6, top_margin=4, bottom_margin=4, accepts_tab=False,
                                     tooltip_text=_(hint))
                frame = Gtk.Frame(hexpand=True)
                frame.add(field)
                source, widget = field.get_buffer(), frame
            else:
                field = widget = source = Gtk.Entry(hexpand=True, placeholder_text=_(hint))
            source.connect('changed', lambda _source: self._changed())
            self.fields[name] = source
            label = self._label(_(title), wrap=False, mnemonic_widget=field)
            grid.attach(label, 0, number, 1, 1)
            grid.attach(widget, 1, number, 1, 1)
        side.pack_start(grid, False, False, 0)

        side = tab('picture', _("Picture"))
        line = self._box(False)
        self.query = Gtk.SearchEntry(hexpand=True, placeholder_text=_("Search free photos, in English"))
        self.query.connect('activate', lambda _entry: self._find_pictures())
        self.kind = Gtk.ComboBoxText()
        for name, title in (('photo', _("Photos")), ('art', _("Museum art")), ('space', _("Space"))):
            self.kind.append(name, title)
        self.kind.set_active_id('photo')
        line.pack_start(self.query, True, True, 0)
        line.pack_start(self.kind, False, False, 0)
        line.pack_start(self._button(_("Searc_h"), self._find_pictures), False, False, 0)
        side.pack_start(line, False, False, 0)
        self.pictures = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=4,
                                    min_children_per_line=4, row_spacing=2, column_spacing=2)
        side.pack_start(self.pictures, False, False, 0)
        self.picture_note = self._label('', 'create-dim', max_width_chars=44)
        side.pack_start(self.picture_note, False, False, 0)
        side.pack_start(self._button(_("Add _Your Own…"), self._add_own, halign=Gtk.Align.START), False, False, 0)

        side = tab('look', _("Look"))
        cards = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=5, min_children_per_line=5,
                            homogeneous=True)
        cards, self.result_looks = self._choices(dl.LAYOUTS, lambda entry: self._layout_card(entry, 92), None,
                                                 lambda name: self._change('layout', name), cards)
        # The ones for the occasion come first. Those for another one would only hide the colors below.
        names = {self.result_looks[entry[0]]: entry[0] for entry in dl.LAYOUTS}
        order = [entry[0] for entry in dl.LAYOUTS]
        special = {entry[0] for entry in occasions.TEMPLATES}

        def place(child):
            name = names[child.get_child()]
            return name not in self._made(), order.index(name)

        def fits(child):
            name = names[child.get_child()]
            return name not in special or name in self._made() or name == (self.design or {}).get('layout')
        cards.set_sort_func(lambda one, other: (place(one) > place(other)) - (place(one) < place(other)))
        cards.set_filter_func(fits)
        self.result_cards = cards
        side.pack_start(cards, False, False, 0)

        side.pack_start(self._label(_("Colors"), 'create-heading', margin_top=8), False, False, 0)
        self.palette_box = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=6)
        side.pack_start(self.palette_box, False, False, 0)

        side.pack_start(self._label(_("Lettering of the title"), 'create-heading', margin_top=8), False, False, 0)
        box, self.letterings = self._choices(dl.LETTERINGS, lambda entry: self._label(_(entry[1]), wrap=False), None,
                                             lambda name: self._change('lettering', name))
        side.pack_start(box, False, False, 0)

        self.result_note = self._label('', max_width_chars=80)
        page.pack_start(self.result_note, False, False, 0)
        bottom = self._box(False, 8)
        bottom.pack_start(self._button(_("_Back"), lambda: self._show('ask')), False, False, 0)
        self.again_button = self._button(_("Another _Idea"), lambda: self._make(True))
        self.again_button.set_tooltip_text(_("The AI makes a new design in another look"))
        bottom.pack_start(self.again_button, False, False, 0)
        self.open_button = self._button(_("_Open in GIMPCraft"), self._open, True)
        self.open_button.set_size_request(180, 40)
        self.open_button.set_tooltip_text(_("Every text and picture is a layer that you can still change"))
        bottom.pack_end(self.open_button, False, False, 0)
        page.pack_start(bottom, False, False, 0)
        return page

    def _open_result(self, design):
        self.filling = True
        self.design = design
        for name, field in self.fields.items():
            field.set_text(design['words'].get(name, ''))
        self.query.set_text(design.get('search') or '')
        self.kind.set_active_id(design.get('kind') or 'photo')
        self._show_palettes()
        self.result_cards.invalidate_sort()
        self.result_cards.invalidate_filter()
        self.result_looks[design['layout']].set_active(True)
        self.letterings[design['lettering']].set_active(True)
        self.again_button.set_visible(self._local_ready() and self.settings.get('ai') != 'none')
        self.filling = False
        self._show_pictures()
        self._say('')
        self.tabs.set_visible_child_name('words')
        self._show('result')
        self._redraw()

    def _show_palettes(self):
        entries = list(dl.PALETTES)
        for path in self.references[:1]:
            try:
                own = dl.palette_from_colors(design_builder.colors_of(
                    design_builder.readable_file(path, design_jobs.cache())))
            except GLib.Error:
                continue
            entries.insert(0, own)
            if not self.design.get('own_colors'):
                self.design['palette'] = own
        for child in self.palette_box.get_children():
            child.destroy()
        chosen = self.design['palette'] if isinstance(self.design['palette'], str) else self.design['palette'][0]
        table = {entry[0]: entry for entry in entries}

        def change(name):
            self.design['own_colors'] = True
            self._change('palette', table[name])
        self._choices(entries, self._swatch, chosen, change, self.palette_box)
        self.palette_box.show_all()

    def _show_pictures(self):
        for child in self.pictures.get_children():
            child.destroy()
        self.filling = True
        for picture in self.own + self.found:
            own = isinstance(picture, str)
            try:
                thumb = self._thumb(picture if own else picture['small'], 76)
            except (GLib.Error, OSError):
                continue
            button = self.Gtk.ToggleButton(relief=self.Gtk.ReliefStyle.NONE, active=picture in self.chosen[:self._most()])
            button.get_style_context().add_class('create-choice')
            button.add(self.Gtk.Image.new_from_pixbuf(thumb))
            text = os.path.basename(picture) if own else '%s\n%s' % (picture['title'], photo_sources.credit(picture))
            button.set_tooltip_text(text)
            button.get_accessible().set_name(text)
            button.connect('toggled', self._on_picture, picture)
            self.pictures.add(button)
        self.filling = False
        self.pictures.show_all()
        self._show_count()

    def _most(self):
        return dl.find(dl.LAYOUTS, self.design['layout'])[3]

    def _show_count(self):
        self.picture_note.set_text(_("This look shows up to five pictures. Click them on or off.")
                                   if self._most() > 1 else '')

    def _on_picture(self, _button, picture):
        if self.filling:
            return
        self.chosen = self.chosen[:self._most()]
        if picture in self.chosen:
            self.chosen.remove(picture)
        elif self._most() > 1:
            self.chosen = (self.chosen + [picture])[-self._most():]
        else:
            self.chosen = [picture]
        self._show_pictures()
        if isinstance(picture, str) or picture.get('large'):
            self._changed()
            return

        def failed(error):
            self._say(error)
        self._say(_("Getting the photo…"))
        self._run(lambda: self._get_large(picture), lambda _result: (self._say(''), self._changed()), failed)

    def _find_pictures(self):
        words, kind = self.query.get_text().strip(), self.kind.get_active_id()
        if not words:
            self.query.grab_focus()
            return

        def done(found):
            kept = [picture for picture in self.chosen if picture not in found and not isinstance(picture, str)]
            self.found = kept + found
            self._say('' if found else _("No photo was found. Try other words."))
            self._show_pictures()

        def failed(_error):
            self._say(_("The photo websites do not answer. Check the internet connection, or try again later."))
        self._say(_("Looking for photos…"))
        self._run(lambda: self._search(words, kind), done, failed)

    def _add_own(self):
        Gtk = self.Gtk
        dialog = Gtk.FileChooserNative.new(_("Your pictures"), self.window, Gtk.FileChooserAction.OPEN, None, None)
        dialog.set_select_multiple(True)
        chosen = dialog.get_filenames() if dialog.run() == Gtk.ResponseType.ACCEPT else []
        dialog.destroy()
        before = list(self.own)
        self.own_box.add_files(chosen)
        new = [path for path in self.own if path not in before]
        if new:
            self.chosen = (self.chosen + new)[-self._most():]
            self._show_pictures()
            self._changed()

    def _change(self, name, value):
        self.design[name] = value
        if name == 'layout':
            self.chosen = self.chosen or list(self.own) or self.found[:1]
            for picture in self.own + self.found:       # a look with room for more gets more
                if self._most() > 1 and len(self.chosen) < 3 and picture not in self.chosen:
                    self.chosen.append(picture)
            self._show_pictures()
        self._changed()

    def _changed(self):
        """Draws it again when nobody has typed for a moment"""
        if self.filling or not self.design:
            return
        if self.redraw_id:
            GLib.source_remove(self.redraw_id)
        self.redraw_id = GLib.timeout_add(180, self._redraw)

    def _final(self, large=False):
        words = {}
        for name, field in self.fields.items():
            words[name] = (field.get_text(field.get_start_iter(), field.get_end_iter(), False)
                           if isinstance(field, self.Gtk.TextBuffer) else field.get_text())
        shown = self.chosen[:self._most()]
        credits = [photo_sources.credit(picture) for picture in shown if not isinstance(picture, str)]
        words['credit'] = ', '.join(dict.fromkeys(credits))
        files = [design_builder.readable_file(picture, design_jobs.cache()) if isinstance(picture, str)
                 else (large and picture.get('large')) or picture['small'] for picture in shown]
        return dict(self.design, words=words, files=files)

    def _redraw(self):
        if self.redraw_id:
            GLib.source_remove(self.redraw_id)
        self.redraw_id = 0
        try:
            self.pixbuf = design_builder.preview(self._final(), PREVIEW)
        except (GLib.Error, OSError) as error:
            self._say(str(error))
        self.preview.queue_draw()
        return False

    def _draw_preview(self, area, cr):
        if not self.pixbuf:
            return
        width, height = area.get_allocated_width(), area.get_allocated_height()
        factor = self.window.get_scale_factor()
        scale = min((width - 16) / self.pixbuf.get_width(), (height - 16) / self.pixbuf.get_height())
        w, h = max(1, round(self.pixbuf.get_width() * scale)), max(1, round(self.pixbuf.get_height() * scale))
        x, y = (width - w) // 2, (height - h) // 2
        for step in range(6):                       # a soft shadow, as under paper
            cr.set_source_rgba(0, 0, 0, 0.05)
            cr.rectangle(x - step, y - step + 2, w + 2 * step, h + 2 * step)
            cr.fill()
        small = self.pixbuf.scale_simple(w * factor, h * factor, GdkPixbuf.InterpType.BILINEAR)
        cr.scale(1 / factor, 1 / factor)
        self.Gdk.cairo_set_source_pixbuf(cr, small, x * factor, y * factor)
        cr.paint()

    def _open(self):
        waiting = [picture for picture in self.chosen[:self._most()]
                   if not isinstance(picture, str) and not picture.get('large')]

        def build(_result=None):
            try:
                design_jobs.open_design(self._final(True))
            except (GLib.Error, OSError) as error:
                self._say(str(error))
                return
            self.window.destroy()

        if waiting:
            self._say(_("Getting the photo…"))
            self._run(lambda: [self._get_large(picture) for picture in waiting], build, self._say)
        else:
            build()

    # ---- Worker thread ------------------------------------------------------

    def _work(self):
        while True:
            number, job, done, failed = self.jobs.get()
            result = error = None
            if number != self.job:
                continue
            try:
                result = job(number) if job.__code__.co_argcount else job()
            except qwen_engine.Cancelled:
                error = _("Stopped.")
            except (qwen_engine.LocalAiError, photo_sources.SourceError) as problem:
                error = str(problem)
            except Exception as problem:            # it must not stay on "working" for ever
                print('create-with-ai:', repr(problem), file=sys.stderr)
                error = str(problem) or type(problem).__name__
            GLib.idle_add(self._finish, number, done, failed, result, error)

    def _run(self, job, done, failed):
        """Only the last one counts"""
        self.job += 1
        self.jobs.put((self.job, job, done, failed))

    def _finish(self, number, done, failed, result, error):
        if number == self.job and not self.closed:
            if error is None:
                done(result)
            else:
                failed(error)
        return False

    def _stop(self):
        self.job += 1
        threading.Thread(target=self.runner.stop, daemon=True).start()      # can take a second

    def _on_key(self, _window, event):
        if event.keyval == self.Gdk.KEY_Escape:
            self.window.close()
            return True
        if event.keyval in (self.Gdk.KEY_Return, self.Gdk.KEY_KP_Enter) and \
           event.state & self.Gdk.ModifierType.CONTROL_MASK and self.stack.get_visible_child_name() == 'ask':
            self._create()
            return True
        return False

    def _on_destroy(self, _window):
        self.closed = True
        self.job += 1
        if self.redraw_id:
            GLib.source_remove(self.redraw_id)
        if self.poll_id:
            GLib.source_remove(self.poll_id)
        self.runner.stop()
        if not self.bridge:
            self.Gtk.main_quit()


def _run_window(procedure, config, _data):
    if config.get_property('run-mode') != Gimp.RunMode.INTERACTIVE:
        return procedure.new_return_values(Gimp.PDBStatusType.CALLING_ERROR,
                                           GLib.Error('This procedure only works interactively.'))
    window = Window()
    window.Gtk.main()
    return procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())


def create_procedure(plug_in):
    procedure = Gimp.Procedure.new(plug_in, PROC_NAME, Gimp.PDBProcType.PLUGIN, _run_window, None)
    procedure.set_sensitivity_mask(Gimp.ProcedureSensitivityMask.ALWAYS)
    procedure.set_documentation(_("Describe a poster, a card or a post, and get a design you can edit"),
                                _("Uses your own pictures, or free ones from museums, NASA and Wikimedia Commons. "
                                  "Works with an AI on this computer, with an assistant such as Claude, or without AI."),
                                PROC_NAME)
    procedure.set_menu_label(_("Create with _AI..."))
    procedure.set_attribution('GIMPCraft', 'GIMPCraft', '2026')
    procedure.add_menu_path('<Image>/File/Create')
    procedure.add_enum_argument('run-mode', 'Run mode', 'The run mode', Gimp.RunMode, Gimp.RunMode.INTERACTIVE,
                                GObject.ParamFlags.READWRITE)
    return procedure
