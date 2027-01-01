#!/usr/bin/env python3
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


"""Local AI: edit the image by describing the change, with a Qwen model on this computer.

The model is one that is already installed (by Dafin, LM Studio, Ollama...): see qwen_engine.py.
What it may do to the image is the list in gimp_ops.py and slow_ops.py.

used_by: app/display/gimpaichat.c (the button "Ask Qwen"), by the names of the procedures and of READY_FILE
rules:   while the window is there, one of SHOW_PROC_NAME and HIDE_PROC_NAME exists, so that the button knows.
         A hidden window keeps the conversation and the model.
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | ask qwen | button, more tools
"""

import base64
import json
import os
import queue
import sys
import threading

import gi
gi.require_version('Gimp', '3.0')
from gi.repository import Gimp
from gi.repository import GLib
from gi.repository import GObject

import ai_fill
import ai_reimagine
import ai_smile
import background_window
import create_ai
import design_extras
import design_jobs
import gimp_ops
import local_downloads
import easy_edit
import picture_window
import qwen_engine
import save_template
import slow_ops
import storage_window
import templates
import window_parts

def N_(message): return message
def _(message): return GLib.dgettext(None, message)

PROC_NAME = 'python-fu-local-ai'
FEATURES_PROC_NAME = 'python-fu-local-ai-features'
SHOW_PROC_NAME = 'python-fu-local-ai-show'
HIDE_PROC_NAME = 'python-fu-local-ai-hide'
READY_FILE = 'chat-ready'       # is there while the assistant can be used
MAX_ROUNDS = 8
KEEP_MESSAGES = 12

SYSTEM_PROMPT = """You are the assistant inside GIMPCraft, an image editor. You run on this computer.
When the person asks for changes, call the tools until all of them are done, one after the other, and nothing else. \
Then say in one or two short, friendly sentences what you did. No technical words: many people here are beginners.
First the background, then people and things, then light and colour. Use moderate values unless they ask for a strong effect.
When they ask a question, answer it briefly without tools.
Faces of people are found by themselves, those of animals are not: look at the picture and give a box.
If a tool returns an error, try another way, or say what could not be done. Never say that something was done if its \
tool returned an error. If something can't be done with the tools, say so.
Answer in the language of the person's last message."""

EXAMPLES = (N_("Put a tropical beach behind the person"), N_("Make the hair dark red"),
            N_("Blur the background a little"), N_("Make it warmer and sharper"))

# What is shown after each change
DONE = {'edit_photo': N_("Photo"), 'select_thing': N_("Selection"), 'select': N_("Selection"), 'adjust_light': N_("Light"),
        'adjust_color': N_("Colors"), 'blur': N_("Blur"), 'sharpen': N_("Sharpness"),
        'reduce_noise': N_("Less grain"), 'vignette': N_("Dark corners"), 'crop': N_("Crop"), 'resize': N_("Size"),
        'rotate': N_("Turned"), 'flip': N_("Mirrored"), 'add_text': N_("Text"), 'layer': N_("Layer"),
        'new_background': N_("New background"), 'smile_with_teeth': N_("Smile"), 'draw_with_ai': N_("AI Fill")}
DONE_JOBS = {'hair-color': N_("Hair color"), 'clothes-color': N_("Clothes"), 'recolor': N_("Another color"),
             'lip-color': N_("Lip color"), 'smooth-skin': N_("Smooth skin"), 'less-redness': N_("Less redness"),
             'less-shine': N_("Less shine"), 'less-dark-circles': N_("Fewer dark circles"),
             'brighter-eyes': N_("Brighter eyes"), 'whiter-teeth': N_("Whiter teeth"),
             'remove-background': N_("Background removed"), 'blur-background': N_("Background blurred"),
             'color-background': N_("New background"), 'erase': N_("Erased"), 'erase-shadow': N_("Shadow erased"),
             'black-and-white': N_("Black and white"), 'smile': N_("Smile"),
             'straighten': N_("Straightened")}


def what_was_done(name, arguments, result):
    """A few words for the person"""
    job = arguments.get('job', '') if isinstance(arguments, dict) else ''
    text = _(DONE_JOBS.get(job) or (N_("Light") if job.startswith('improve') else N_("Look") if job.startswith('look-') else N_("Face") if job else DONE[name]))
    more = result.get('picture') if isinstance(result, dict) else ''
    return '✓ %s%s' % (text, ': ' + more if more else '')


def mark_ready(own_dir, ready):
    """The button in the program is only there while the assistant can be used"""
    path = os.path.join(own_dir, READY_FILE)
    try:
        if ready and not os.path.exists(path):
            os.makedirs(own_dir, exist_ok=True)
            with open(path, 'w', encoding='ascii'):
                pass
        elif not ready and os.path.exists(path):
            os.remove(path)
    except OSError:
        pass


class Panel:
    """The window. GIMP is only called on the main thread, the model only on the worker thread."""

    def __init__(self, image, plug_in=None):
        gi.require_version('GimpUi', '3.0')
        gi.require_version('Gtk', '3.0')
        from gi.repository import GimpUi, Gtk
        self.Gtk = Gtk
        GimpUi.init(PROC_NAME)

        self.own_dir = os.path.join(Gimp.directory(), 'local-ai')
        self.runner = qwen_engine.Runner(self.own_dir)
        self.models = []
        self.vram = 0
        self.messages = []
        self.busy = False
        self.cancelled = False
        self.jobs = queue.Queue()
        self.work = None
        self.plug_in, self.procedure = plug_in, None
        threading.Thread(target=self._work, daemon=True).start()

        self.window = Gtk.Window(title=_("Ask Qwen"))
        self.window.set_role(PROC_NAME)
        window_parts.belong(self.window)
        self.window.set_default_size(380, 520)
        self.window.connect('destroy', self._on_destroy)
        self.window.connect('key-press-event', self._on_key)
        self.window.connect('focus-in-event', lambda *_args: self._show_choices() and False)
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6, border_width=12)
        self.window.add(box)

        grid = Gtk.Grid(row_spacing=6, column_spacing=6)
        box.pack_start(grid, False, False, 0)
        self.image_combo = Gtk.ComboBoxText(hexpand=True)
        self.image_ids = []
        self.model_combo = Gtk.ComboBoxText(hexpand=True)
        self.model_combo.connect('changed', self._on_model_changed)
        for cell in self.model_combo.get_cells() + self.image_combo.get_cells():
            cell.set_property('ellipsize', 3)
        for row, (text, widget) in enumerate(((_("_Image:"), self.image_combo),
                                              (_("_Model:"), self.model_combo))):
            label = Gtk.Label(label=text, use_underline=True, xalign=0, mnemonic_widget=widget)
            widget.set_no_show_all(True)
            label.set_no_show_all(True)
            widget.bind_property('visible', label, 'visible', GObject.BindingFlags.SYNC_CREATE)
            grid.attach(label, 0, row, 1, 1)
            grid.attach(widget, 1, row, 1, 1)

        scrolled = Gtk.ScrolledWindow(shadow_type=Gtk.ShadowType.IN)
        self.log = Gtk.TextView(editable=False, cursor_visible=False, wrap_mode=Gtk.WrapMode.WORD_CHAR,
                                left_margin=8, right_margin=8, top_margin=8, bottom_margin=8)
        self.log.get_buffer().create_tag('who', weight=700)
        self.log.get_buffer().create_tag('note', style=2, scale=0.9)
        scrolled.add(self.log)
        box.pack_start(scrolled, True, True, 0)

        self.examples = Gtk.FlowBox(selection_mode=Gtk.SelectionMode.NONE, max_children_per_line=2,
                                    row_spacing=4, column_spacing=4)
        for text in EXAMPLES:
            button = Gtk.Button()
            button.add(Gtk.Label(label=_(text), wrap=True, justify=Gtk.Justification.CENTER, max_width_chars=22))
            button.connect('clicked', self._on_example, _(text))
            self.examples.add(button)
        box.pack_start(self.examples, False, False, 0)

        self.status = Gtk.Label(xalign=0, wrap=True)
        box.pack_start(self.status, False, False, 0)
        self.progress = Gtk.ProgressBar(no_show_all=True)
        box.pack_start(self.progress, False, False, 0)

        row = Gtk.Box(spacing=6)
        box.pack_start(row, False, False, 0)
        self.entry = Gtk.Entry(hexpand=True, placeholder_text=_("What should change?"))
        self.entry.connect('activate', self._on_send)
        self.button = Gtk.Button(label=_("_Send"), use_underline=True)
        self.button.connect('clicked', self._on_button)
        row.pack_start(self.entry, True, True, 0)
        row.pack_start(self.button, False, False, 0)

        self._show_choices(image.get_id() if image else 0)
        self._place()
        self.window.show_all()
        self._tell_button()
        self.entry.grab_focus()
        self._note(_("Say what you want, also several things at once. The AI runs on this computer, your picture is not "
                     "uploaded. Ctrl+Z in the picture takes its changes back."))
        self._look_for_models()

    # -- The window -----------------------------------------------------------

    def _show_choices(self, image_id=0):
        """What there is only one of needs no choice. Images are opened and closed while the window is there."""
        images = Gimp.get_images()
        ids = [image.get_id() for image in images]
        before = image_id or int(self.image_combo.get_active_id() or 0)
        if ids != self.image_ids:
            self.image_ids = ids
            self.image_combo.remove_all()
            for image in images:
                self.image_combo.append(str(image.get_id()), image.get_name())
        if ids:
            self.image_combo.set_active_id(str(before if before in ids else ids[0]))
        self.image_combo.set_visible(len(ids) > 1)
        self.model_combo.set_visible(len(self.models) > 1)

    def _place(self):
        """At the right edge the first time, then where the person has put it"""
        from gi.repository import Gdk
        area = Gdk.Display.get_default().get_monitor_at_point(0, 0).get_workarea()
        width, height = 380, min(520, area.height - 80)
        x, y = area.x + area.width - width - 24, area.y + area.height - height - 56
        try:
            x, y, width, height = map(int, self._settings()['place'])
        except (KeyError, TypeError, ValueError):
            pass
        self.window.resize(max(300, width), max(320, height))
        monitor = Gdk.Display.get_default().get_monitor_at_point(x, y).get_workarea()
        self.window.move(min(max(x, monitor.x), monitor.x + monitor.width - 200),
                         min(max(y, monitor.y), monitor.y + monitor.height - 200))

    def _remember_place(self):
        if self.window.get_visible():
            self._save_settings(place=[*self.window.get_position(), *self.window.get_size()])

    def _tell_button(self):
        """The button in the program looks which of the two procedures there is"""
        if not self.plug_in:
            return False
        name = HIDE_PROC_NAME if self.window.get_visible() else SHOW_PROC_NAME
        if self.procedure != name:
            if self.procedure:
                self.plug_in.remove_temp_procedure(self.procedure)
            procedure = Gimp.Procedure.new(self.plug_in, name, Gimp.PDBProcType.TEMPORARY, self._on_button_of_program, None)
            procedure.set_documentation(_("Show or hide the assistant"), _("Only for the button \"Ask Qwen\"."), name)
            procedure.set_attribution('GIMPCraft', 'GIMPCraft', '2026')
            procedure.add_int_argument('image-id', _("_Image"), _("The image in front, or 0"), 0, 2 ** 31 - 1, 0,
                                       GObject.ParamFlags.READWRITE)
            self.plug_in.add_temp_procedure(procedure)
            self.procedure = name
        return False

    def _on_button_of_program(self, procedure, config, _data):
        image_id = config.get_property('image-id')
        if procedure.get_name() == HIDE_PROC_NAME:
            self.hide()
        else:
            self._show_choices(image_id)
            self._place()
            self.window.show()
            self.window.present()
            self.entry.grab_focus()
            GLib.idle_add(self._tell_button)        # not while this procedure is running
        return procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())

    def hide(self):
        self._remember_place()
        self.window.hide()
        GLib.idle_add(self._tell_button)

    def _on_key(self, _window, event):
        from gi.repository import Gdk
        if event.keyval == Gdk.KEY_Escape and self.plug_in:
            self.hide()
            return True
        return False

    def _on_example(self, _button, text):
        if not self.busy:
            self.entry.set_text(text)
            self._on_send(None)

    # -- Worker thread --------------------------------------------------------

    def _work(self):
        while True:
            job, done = self.jobs.get()
            result, error = None, None
            try:
                result = job()
            except qwen_engine.Cancelled:
                error = _("Stopped.")
            except (qwen_engine.LocalAiError, OSError, ValueError) as problem:
                error = str(problem)
            GLib.idle_add(self._finish, done, result, error)

    def _run(self, job, done, status):
        self.busy, self.cancelled = True, False
        self.status.set_text(status)
        self.button.set_label(_("S_top"))
        self.entry.set_sensitive(False)
        self.jobs.put((job, done))

    def _finish(self, done, result, error):
        self.busy = False
        self.status.set_text('')
        self.progress.hide()
        self.button.set_label(_("_Send"))
        self.entry.set_sensitive(True)
        self.entry.grab_focus()
        if error:
            self._note(error)
        done(result, error)
        return False

    def _show_status(self, text):
        """From the worker thread."""
        GLib.idle_add(lambda: self.status.set_text(text) if self.busy else None)

    def _on_main(self, function, *args):
        """From the worker thread: runs function on the main thread and waits for its result."""
        answer = queue.Queue()

        def call():
            try:
                answer.put((function(*args), None))
            except Exception as error:
                answer.put((None, error))
            return False

        GLib.idle_add(call)
        result, error = answer.get()
        if error:
            raise qwen_engine.LocalAiError(str(error))
        return result

    # -- Choosing or downloading a model --------------------------------------

    def _config_path(self):
        return os.path.join(self.own_dir, 'settings.json')

    def _settings(self):
        try:
            with open(self._config_path(), encoding='utf-8') as f:
                saved = json.load(f)
            return saved if isinstance(saved, dict) else {}
        except (OSError, ValueError):
            return {}

    def _save_settings(self, **changes):
        try:
            settings = {**self._settings(), **changes}
            os.makedirs(self.own_dir, exist_ok=True)
            with open(self._config_path(), 'w', encoding='utf-8') as f:
                json.dump(settings, f)
        except OSError:
            pass

    def _saved_model(self):
        return self._settings().get('model', '')

    def _look_for_models(self):
        def job():
            return (qwen_engine.find_models(self.own_dir), qwen_engine.find_engines(self.own_dir),
                    qwen_engine.vram_gb())
        self._run(job, self._show_models, _("Looking for a Qwen model on this computer..."))

    def _show_models(self, result, error):
        if error:
            return
        self.models, engines, self.vram = result
        self.runner.use_vision = self.vram >= 4
        pick = qwen_engine.pick_model(self.models, self._saved_model(), self.vram)
        self.model_combo.remove_all()
        for model in self.models:
            self.model_combo.append(model.key, model.label)
        if pick:
            self.model_combo.set_active_id(pick.key)
            self._note(_("Using %s, which is already on this computer.") % pick.label)
        self._show_choices()
        mark_ready(self.own_dir, bool(pick) and (pick.kind != 'gguf' or bool(engines)))
        if not pick:
            self._offer_download(True, not engines)
        elif pick.kind == 'gguf' and not engines:
            self._offer_download(False, True)

    def _offer_download(self, need_model, need_engine):
        if need_model:
            question = _("No Qwen model was found on this computer. Download %(name)s (%(size).1f GB)?") % {
                'name': qwen_engine.DEFAULT_MODEL_NAME, 'size': qwen_engine.DEFAULT_MODEL_GB}
        else:
            question = _("The model is here, but the program that runs it (llama.cpp, under 100 MB) is not. "
                         "Download it?")
        dialog = self.Gtk.MessageDialog(transient_for=self.window, modal=True, text=question,
                                        message_type=self.Gtk.MessageType.QUESTION,
                                        buttons=self.Gtk.ButtonsType.NONE)
        dialog.add_buttons(_("_Not Now"), self.Gtk.ResponseType.CANCEL, _("_Download"), self.Gtk.ResponseType.OK)
        answer = dialog.run()
        dialog.destroy()
        if answer != self.Gtk.ResponseType.OK:
            return

        def report(done, total):
            GLib.idle_add(self._show_progress, done, total)

        def job():
            if need_engine:
                qwen_engine.download_engine(self.own_dir, self.vram >= 4, report, lambda: self.cancelled)
            if need_model:
                qwen_engine.download_model(self.own_dir, report, lambda: self.cancelled)

        self._run(job, lambda _result, error: error or self._look_for_models(), _("Downloading..."))

    def _show_progress(self, done, total):
        if self.busy and total:
            self.progress.show()
            self.progress.set_fraction(min(1.0, done / total))
        return False

    def _on_model_changed(self, combo):
        key = combo.get_active_id()
        if not key or self.busy:
            return
        self._save_settings(model=key)

    # -- Conversation ---------------------------------------------------------

    def _image(self):
        self._show_choices()
        image_id = int(self.image_combo.get_active_id() or 0)
        return Gimp.Image.get_by_id(image_id) if image_id else None

    def _on_button(self, _button):
        if self.busy:
            self.cancelled = True
            if self.work and self.work.filler:
                self.work.filler.stop()
            # Off the main thread: ending the model can take a few seconds.
            threading.Thread(target=self.runner.stop, daemon=True).start()
        else:
            self._on_send(None)

    def _on_send(self, _widget):
        text = self.entry.get_text().strip()
        if not text or self.busy:
            return
        model = next((m for m in self.models if m.key == self.model_combo.get_active_id()), None)
        if not model:
            self._look_for_models()
            return
        image = self._image()
        self.examples.hide()
        self.entry.set_text('')
        self._say(_("You"), text)
        self._run(lambda: self._converse(model, image, text), self._show_answer, _("Thinking..."))

    def _converse(self, model, image, text):
        """On the worker thread: asks, runs the tools it calls, and repeats until it answers."""
        self.runner.ensure(model, lambda _what: self._show_status(_("Loading the AI model...")))
        self._show_status(_("Thinking..."))
        content = text
        if image:
            info = self._on_main(gimp_ops.run, image, 'get_image_info', {})[1]
            content = '%s\n\n[The image now: %s]' % (text, json.dumps(info, ensure_ascii=False))
        else:
            content = text + '\n\n[No image is open.]'
        # Only the words are kept for later turns: an old picture or state would mislead the model.
        turn = [{'role': 'user', 'content': content}]
        if image and not self.runner.can_see:
            turn[0]['content'] += '\n[You can not see the picture.]'
        elif image:
            picture = self._on_main(self._picture, image)
            if picture:
                turn[0]['content'] = [{'type': 'text', 'text': content},
                                      {'type': 'image_url', 'image_url': {'url': picture}}]
        answer = ''
        self.work = slow_ops.Work(self._on_main, self._show_status, lambda: self.cancelled,
                                  lambda: self.runner.stop() if model.kind == 'gguf' else None)
        for _round in range(MAX_ROUNDS):
            # What an AI has drawn needed the memory of this one
            self.runner.ensure(model, lambda _what: self._show_status(_("Loading the AI model...")))
            self._show_status(_("Thinking..."))
            message = self.runner.chat([{'role': 'system', 'content': SYSTEM_PROMPT}] + self.messages + turn,
                                       gimp_ops.TOOLS + slow_ops.TOOLS if image else None)
            answer = message['content']
            calls = message.get('tool_calls') or []
            if not calls or not image:
                break
            turn.append({'role': 'assistant', 'content': answer, 'tool_calls': calls})
            for call in calls:
                if self.cancelled:
                    raise qwen_engine.Cancelled()
                name, arguments = call['function']['name'], self._arguments(call)
                worked, result = self._run_tool(image, name, arguments)
                turn.append({'role': 'tool', 'tool_call_id': call.get('id', ''),
                             'content': json.dumps(result, ensure_ascii=False)})
                if worked and name not in gimp_ops.READ_ONLY:
                    self._on_main(self._note, what_was_done(name, arguments, result))
            if self.cancelled:
                raise qwen_engine.Cancelled()
        else:
            answer = answer or _("I stopped after several steps. Check the image.")
        self.messages += [{'role': 'user', 'content': text}, {'role': 'assistant', 'content': answer}]
        self.messages = self.messages[-KEEP_MESSAGES:]
        self.runner.idle()
        return answer

    @staticmethod
    def _arguments(call):
        arguments = call['function'].get('arguments') or {}
        if isinstance(arguments, str):
            try:
                arguments = json.loads(arguments)
            except ValueError:
                arguments = None
        return arguments

    def _run_tool(self, image, name, arguments):
        """On the worker thread. Each one is a step for Undo."""
        if not self._on_main(image.is_valid):
            raise qwen_engine.LocalAiError(_("The image was closed."))
        self._show_status(_("Working..."))
        if name in slow_ops.SLOW:
            return slow_ops.run(image, name, arguments, self.work)

        def run():
            image.undo_group_start()
            Gimp.context_push()
            try:
                return gimp_ops.run(image, name, arguments)
            finally:
                Gimp.context_pop()
                image.undo_group_end()
                Gimp.displays_flush()
        return self._on_main(run)

    @staticmethod
    def _picture(image):
        pixbuf = image.get_thumbnail(512, 512, Gimp.PixbufTransparency.SMALL_CHECKS)
        if not pixbuf:
            return None
        ok, data = pixbuf.save_to_bufferv('png', [], [])
        return 'data:image/png;base64,' + base64.b64encode(data).decode() if ok else None

    def _show_answer(self, result, error):
        if error:
            return
        self._say('Qwen', result or _("Done."))

    # -- The text area --------------------------------------------------------

    def _append(self, text, *tags):
        buffer = self.log.get_buffer()
        buffer.insert_with_tags_by_name(buffer.get_end_iter(), text, *tags)
        GLib.idle_add(lambda: self.log.scroll_to_iter(buffer.get_end_iter(), 0, False, 0, 0) and False)

    def _say(self, who, text):
        self._append(who + '\n', 'who')
        self._append(text + '\n\n')

    def _note(self, text):
        self._append(text + '\n\n', 'note')

    def _on_destroy(self, _window):
        self.cancelled = True
        if self.work and self.work.filler:
            self.work.filler.stop()
        self.runner.stop()
        self.Gtk.main_quit()


def local_ai(procedure, run_mode, image, drawables, config, data):
    if run_mode != Gimp.RunMode.INTERACTIVE:
        return procedure.new_return_values(Gimp.PDBStatusType.CALLING_ERROR,
                                           GLib.Error('This procedure only works interactively.'))
    for name in (SHOW_PROC_NAME, HIDE_PROC_NAME):      # from the menu, while it is there already
        other = Gimp.get_pdb().lookup_procedure(name)
        if other:
            if name == SHOW_PROC_NAME:
                config = other.create_config()
                config.set_property('image-id', image.get_id() if image else 0)
                other.run(config)
            return procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())
    plug_in = procedure.get_plug_in()
    plug_in.set_pdb_error_handler(Gimp.PDBErrorHandler.PLUGIN)      # the assistant is told, no window for the person
    plug_in.persistent_enable()                 # to hear the button while the window is there
    panel = Panel(image, plug_in)
    panel.Gtk.main()
    return procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())


def features(procedure, config, data):
    """For the list of optional features, app/dialogs/optional-features.c."""
    own_dir, feature = ai_fill.own_dir(), config.get_property('feature')
    action = config.get_property('action')
    try:
        if feature not in local_downloads.FEATURES or action not in ('status', 'install', 'remove'):
            raise qwen_engine.LocalAiError(_("There is no such feature or action."))
        if action == 'install':
            Gimp.progress_init(_("Downloading..."))     # from here on it can be canceled
            local_downloads.install(own_dir, feature, Gimp.progress_update, lambda: False)
        elif action == 'remove':
            local_downloads.remove(own_dir, feature)
        needed, installed, name = local_downloads.status(own_dir, feature)
        if feature == 'chat':
            mark_ready(own_dir, needed == 0)
    except (qwen_engine.LocalAiError, OSError, ValueError) as error:
        return procedure.new_return_values(Gimp.PDBStatusType.EXECUTION_ERROR,
                                           GLib.Error.new_literal(Gimp.PlugIn.error_quark(), str(error), 0))
    values = procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())
    for position, (kind, value) in enumerate(((GObject.TYPE_INT, needed), (GObject.TYPE_INT, installed),
                                              (GObject.TYPE_STRING, name)), 1):
        values.remove(position)
        values.insert(position, GObject.Value(kind, value))
    return values


class LocalAi(Gimp.PlugIn):
    def do_set_i18n(self, procname):
        return True, 'gimp30-python', None

    def do_query_procedures(self):
        return [PROC_NAME, ai_fill.PROC_NAME, ai_reimagine.PROC_NAME, ai_smile.PROC_NAME, FEATURES_PROC_NAME,
                create_ai.PROC_NAME, design_jobs.PROC_NAME, templates.PROC_NAME, background_window.PROC_NAME,
                easy_edit.PROC_NAME, easy_edit.HUE_PROC_NAME, picture_window.PROC_NAME, design_extras.PROC_NAME,
                storage_window.PROC_NAME, storage_window.GET_PROC_NAME, save_template.PROC_NAME]

    def do_create_procedure(self, name):
        if name == ai_fill.PROC_NAME:
            return ai_fill.create_procedure(self)
        if name == ai_smile.PROC_NAME:
            return ai_smile.create_procedure(self)
        if name == ai_reimagine.PROC_NAME:
            return ai_reimagine.create_procedure(self)
        if name == create_ai.PROC_NAME:
            return create_ai.create_procedure(self)
        if name == design_jobs.PROC_NAME:
            return design_jobs.create_procedure(self)
        if name == templates.PROC_NAME:
            return templates.create_procedure(self)
        if name in storage_window.create_procedures():
            return storage_window.create_procedures()[name](self)
        if name == save_template.PROC_NAME:
            return save_template.create_procedure(self)
        if name == background_window.PROC_NAME:
            return background_window.create_procedure(self)
        if name == picture_window.PROC_NAME:
            return picture_window.create_procedure(self)
        if name == design_extras.PROC_NAME:
            return design_extras.create_procedure(self)
        if name in (easy_edit.PROC_NAME, easy_edit.HUE_PROC_NAME):
            return easy_edit.create_procedure(self, name)
        if name == FEATURES_PROC_NAME:
            procedure = Gimp.Procedure.new(self, name, Gimp.PDBProcType.PLUGIN, features, None)
            procedure.set_documentation(_("Download or remove what Local AI needs"),
                                        _("Only for the list of optional features."), name)
            procedure.set_attribution('GIMPCraft', 'GIMPCraft', '2026')
            flags = GObject.ParamFlags.READWRITE
            procedure.add_string_argument('feature', _("_Feature"), ', '.join(local_downloads.FEATURES), '', flags)
            procedure.add_string_argument('action', _("_Action"), 'status, install, remove', 'status', flags)
            procedure.add_int_return_value('needed', _("Needed"), _("Megabytes to download, 0 if it is ready"),
                                           0, 2 ** 31 - 1, 0, flags)
            procedure.add_int_return_value('installed', _("Installed"), _("Megabytes GIMPCraft has downloaded"),
                                           0, 2 ** 31 - 1, 0, flags)
            procedure.add_string_return_value('name', _("Name"), _("The model"), '', flags)
            return procedure
        procedure = Gimp.ImageProcedure.new(self, name, Gimp.PDBProcType.PLUGIN, local_ai, None)
        procedure.set_sensitivity_mask(Gimp.ProcedureSensitivityMask.DRAWABLE |
                                       Gimp.ProcedureSensitivityMask.DRAWABLES |
                                       Gimp.ProcedureSensitivityMask.NO_DRAWABLES |
                                       Gimp.ProcedureSensitivityMask.NO_IMAGE)
        procedure.set_documentation(_("Edit the image by describing the change"),
                                    _("Runs a Qwen model on this computer. A model that Dafin, LM Studio, "
                                      "Ollama or Hugging Face tools already installed is used as it is."),
                                    name)
        procedure.set_menu_label(_("Ask _Qwen..."))
        procedure.set_attribution('GIMPCraft', 'GIMPCraft', '2026')
        procedure.add_menu_path('<Image>/Filters')
        return procedure


Gimp.main(LocalAi.__gtype__, sys.argv)
