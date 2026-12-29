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
What it may do to the image is the list in gimp_ops.py.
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
import templates
import window_parts

def N_(message): return message
def _(message): return GLib.dgettext(None, message)

PROC_NAME = 'python-fu-local-ai'
FEATURES_PROC_NAME = 'python-fu-local-ai-features'
MAX_ROUNDS = 6
KEEP_MESSAGES = 12

SYSTEM_PROMPT = """You are the assistant inside GIMPCraft, an image editor based on GIMP. You run on this computer.
When the person asks for a change to the image, call the tools, then say in one short sentence what you did. \
Make every change they asked for, in one go, and nothing else. Use moderate values unless they ask for a strong effect.
When they ask a question, answer it briefly without tools.
You have only the tools listed. If something cannot be done with them (removing an object, making new pictures), \
say so. For those two, tell them to select the area and choose Edit > AI Fill.
Never say a change was made if its tool returned an error.
Answer in the language of the person's last message."""


class Panel:
    """The window. GIMP is only called on the main thread, the model only on the worker thread."""

    def __init__(self, image):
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
        threading.Thread(target=self._work, daemon=True).start()

        self.window = Gtk.Window(title=_("Local AI"))
        self.window.set_role(PROC_NAME)
        window_parts.belong(self.window)
        self.window.set_default_size(420, 560)
        self.window.connect('destroy', self._on_destroy)
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6, border_width=12)
        self.window.add(box)

        grid = Gtk.Grid(row_spacing=6, column_spacing=6)
        box.pack_start(grid, False, False, 0)
        self.image_combo = GimpUi.ImageComboBox.new(None, None)
        self.image_combo.set_hexpand(True)
        if image:
            self.image_combo.set_active(image.get_id())
        self.model_combo = Gtk.ComboBoxText(hexpand=True)
        self.model_combo.connect('changed', self._on_model_changed)
        for cell in self.model_combo.get_cells():
            cell.set_property('ellipsize', 3)
        for row, (text, widget) in enumerate(((_("_Image:"), self.image_combo),
                                              (_("_Model:"), self.model_combo))):
            label = Gtk.Label(label=text, use_underline=True, xalign=0, mnemonic_widget=widget)
            grid.attach(label, 0, row, 1, 1)
            grid.attach(widget, 1, row, 1, 1)

        scrolled = Gtk.ScrolledWindow(shadow_type=Gtk.ShadowType.IN)
        self.log = Gtk.TextView(editable=False, cursor_visible=False, wrap_mode=Gtk.WrapMode.WORD_CHAR,
                                left_margin=8, right_margin=8, top_margin=8, bottom_margin=8)
        self.log.get_buffer().create_tag('who', weight=700)
        self.log.get_buffer().create_tag('note', style=2, scale=0.9)
        scrolled.add(self.log)
        box.pack_start(scrolled, True, True, 0)

        self.status = Gtk.Label(xalign=0, wrap=True)
        box.pack_start(self.status, False, False, 0)
        self.progress = Gtk.ProgressBar(no_show_all=True)
        box.pack_start(self.progress, False, False, 0)

        row = Gtk.Box(spacing=6)
        box.pack_start(row, False, False, 0)
        self.entry = Gtk.Entry(hexpand=True, placeholder_text=_("For example: make it warmer and sharper"))
        self.entry.connect('activate', self._on_send)
        self.button = Gtk.Button(label=_("_Send"), use_underline=True)
        self.button.connect('clicked', self._on_button)
        row.pack_start(self.entry, True, True, 0)
        row.pack_start(self.button, False, False, 0)

        self.window.show_all()
        self.entry.grab_focus()
        self._note(_("Describe a change or ask a question. The AI runs on this computer and nothing is "
                     "uploaded. Edit > Undo takes its changes back."))
        self._look_for_models()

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

    def _saved_model(self):
        try:
            with open(self._config_path(), encoding='utf-8') as f:
                return json.load(f).get('model', '')
        except (OSError, ValueError, AttributeError):
            return ''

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
        try:
            os.makedirs(self.own_dir, exist_ok=True)
            with open(self._config_path(), 'w', encoding='utf-8') as f:
                json.dump({'model': key}, f)
        except OSError:
            pass

    # -- Conversation ---------------------------------------------------------

    def _image(self):
        ok, image_id = self.image_combo.get_active()
        return Gimp.Image.get_by_id(image_id) if ok and image_id > 0 else None

    def _on_button(self, _button):
        if self.busy:
            self.cancelled = True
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
        if image and self.runner.can_see:
            picture = self._on_main(self._picture, image)
            if picture:
                turn[0]['content'] = [{'type': 'text', 'text': content},
                                      {'type': 'image_url', 'image_url': {'url': picture}}]
        done = []
        answer = ''
        for _round in range(MAX_ROUNDS):
            message = self.runner.chat([{'role': 'system', 'content': SYSTEM_PROMPT}] + self.messages + turn,
                                       gimp_ops.TOOLS if image else None)
            answer = message['content']
            calls = message.get('tool_calls') or []
            if not calls or not image:
                break
            turn.append({'role': 'assistant', 'content': answer, 'tool_calls': calls})
            for call, (worked, result) in zip(calls, self._on_main(self._run_tools, image, calls)):
                turn.append({'role': 'tool', 'tool_call_id': call.get('id', ''),
                             'content': json.dumps(result, ensure_ascii=False)})
                name = call['function']['name']
                if worked and name not in gimp_ops.READ_ONLY:
                    done.append('%s %s' % (name, call['function'].get('arguments') or ''))
            if self.cancelled:
                raise qwen_engine.Cancelled()
        else:
            answer = answer or _("I stopped after several steps. Check the image.")
        self.messages += [{'role': 'user', 'content': text}, {'role': 'assistant', 'content': answer}]
        self.messages = self.messages[-KEEP_MESSAGES:]
        self.runner.idle()
        return answer, done

    def _run_tools(self, image, calls):
        if not image.is_valid():
            raise qwen_engine.LocalAiError(_("The image was closed."))
        results = []
        image.undo_group_start()
        Gimp.context_push()
        try:
            for call in calls:
                arguments = call['function'].get('arguments') or {}
                if isinstance(arguments, str):
                    try:
                        arguments = json.loads(arguments)
                    except ValueError:
                        arguments = None
                results.append(gimp_ops.run(image, call['function']['name'], arguments))
        finally:
            Gimp.context_pop()
            image.undo_group_end()
            Gimp.displays_flush()
        return results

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
        answer, done = result
        for line in done:
            self._note(line)
        self._say('Qwen', answer or _("Done."))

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
        self.runner.stop()
        self.Gtk.main_quit()


def local_ai(procedure, run_mode, image, drawables, config, data):
    if run_mode != Gimp.RunMode.INTERACTIVE:
        return procedure.new_return_values(Gimp.PDBStatusType.CALLING_ERROR,
                                           GLib.Error('This procedure only works interactively.'))
    panel = Panel(image)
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
                easy_edit.PROC_NAME, easy_edit.HUE_PROC_NAME, picture_window.PROC_NAME, design_extras.PROC_NAME]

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
        procedure.set_menu_label(_("_Local AI (Qwen)..."))
        procedure.set_attribution('GIMPCraft', 'GIMPCraft', '2026')
        procedure.add_menu_path('<Image>/Filters')
        return procedure


Gimp.main(LocalAi.__gtype__, sys.argv)
