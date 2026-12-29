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

"""AI Fill: fills the selection from a description, or removes what is in it.

Nothing outside the selection can change: the result is a new layer whose mask is the selection, and
the layers under it are never written to. See fill_engine.py for the model, and
app/display/gimpdisplayshell-fillbox.c for the box on the picture, which runs this.
"""

import array
import os
import queue
import random
import shutil
import tempfile
import threading

import gi
gi.require_version('Gimp', '3.0')
gi.require_version('Gegl', '0.4')
from gi.repository import Gegl
from gi.repository import Gimp
from gi.repository import Gio
from gi.repository import GLib
from gi.repository import GObject

import fill_engine
import match_light
import window_parts
from qwen_engine import Cancelled, LocalAiError

def N_(message): return message
def _(message): return GLib.dgettext(None, message)

PROC_NAME = 'python-fu-ai-fill'
RESULT_PARASITE = 'gimpcraft-ai-fill'       # the box on the picture finds the results by it
MASK_FORMAT = 'Y float'
REFERENCE_SIDE = 768          # of a reference picture; more needs more graphics memory


def own_dir():
    return os.path.join(Gimp.directory(), 'local-ai')


class Job:
    """One fill. __init__ and finish() use GIMP (main thread); generate() does not (any thread)."""

    keeps_skin = False                          # what is drawn is a face that is there already

    def __init__(self, image, model, removing=False, references=()):
        self.removing = removing
        self.image = image
        self.model = model
        self.folder = None
        self.references = []                    # PNG files in self.folder
        if not fill_engine.MODELS[model].edits:
            references = ()
        elif len(references) > fill_engine.MAX_REFERENCES:
            raise LocalAiError(_("Use at most %d reference pictures.") % fill_engine.MAX_REFERENCES)
        _ok, not_empty, *bounds = Gimp.Selection.bounds(image)
        if not not_empty:
            raise LocalAiError(_("Select the area to fill first."))
        self.x, self.y, self.width, self.height, *self.size = fill_engine.crop_for(
            bounds, image.get_width(), image.get_height(),
            fill_engine.area_for(model, references, fill_engine.is_slow(own_dir())))
        os.makedirs(own_dir(), exist_ok=True)
        self.folder = tempfile.mkdtemp(prefix='fill-', dir=own_dir())
        try:
            self._export()
            for number, path in enumerate(references, 1):
                self._export_reference(path, number)
        except Exception:
            self.close()
            raise

    def _export(self):
        """Writes what the model needs from a copy, so the image itself is not touched."""
        copy = self.image.duplicate()
        try:
            copy.undo_disable()
            if copy.get_base_type() != Gimp.ImageBaseType.RGB:
                copy.convert_rgb()
            copy.convert_color_profile(Gimp.ColorProfile.new_rgb_srgb(),
                                       Gimp.ColorRenderingIntent.RELATIVE_COLORIMETRIC, True)
            if copy.get_precision() != Gimp.Precision.U8_NON_LINEAR:
                copy.convert_precision(Gimp.Precision.U8_NON_LINEAR)
            # A line drawn around something is seldom exact, and what is left of its edge shows.
            if self.removing:
                # Little: what is selected by a click is exact, and the neighbors must stay as they are.
                Gimp.Selection.grow(copy, max(3, round(max(copy.get_width(), copy.get_height()) / 300)))
                hidden = Gimp.Selection.save(copy)
            # From the selection itself: a channel made from it has other values at soft edges.
            self.mask = (copy if self.removing else self.image).get_selection().get_buffer().get(
                Gegl.Rectangle.new(self.x, self.y, self.width, self.height), 1.0, MASK_FORMAT, Gegl.AbyssPolicy.NONE)
            # The model works in blocks of 16 pixels and must also cover a soft or slanted edge.
            Gimp.Selection.grow(copy, max(1, round(8 * self.width / self.size[0])))
            area = Gimp.Selection.save(copy)
            Gimp.Selection.none(copy)
            copy.crop(self.width, self.height, self.x, self.y)
            copy.scale(*self.size)

            mask = Gimp.Image.new(*self.size, Gimp.ImageBaseType.GRAY)
            try:
                layer = Gimp.Layer.new_from_drawable(area, mask)
                mask.insert_layer(layer, None, 0)
                everything = Gimp.DrawableFilter.new(layer, 'gimp:threshold', '')
                everything.get_config().set_property('low', 0.01)       # also what is only partly selected
                layer.merge_filter(everything)
                self._save(mask, 'mask.png')
            finally:
                mask.delete()

            copy.remove_channel(area)
            Gimp.context_push()
            try:
                Gimp.context_set_background(Gegl.Color.new('white'))
                copy.flatten()
            finally:
                Gimp.context_pop()
            if self.removing:
                self._hide(copy, hidden)
            self._save(copy, 'picture.png')
        finally:
            copy.delete()

    def _export_reference(self, path, number):
        """A small PNG of a picture of any kind that GIMP can open."""
        try:
            picture = Gimp.file_load(Gimp.RunMode.NONINTERACTIVE, Gio.File.new_for_path(path))
        except GLib.Error:
            picture = None
        if not picture:
            raise LocalAiError(_("The reference picture could not be opened: %s") % os.path.basename(path))
        try:
            picture.undo_disable()
            if picture.get_base_type() != Gimp.ImageBaseType.RGB:
                picture.convert_rgb()
            picture.convert_color_profile(Gimp.ColorProfile.new_rgb_srgb(),
                                          Gimp.ColorRenderingIntent.RELATIVE_COLORIMETRIC, True)
            if picture.get_precision() != Gimp.Precision.U8_NON_LINEAR:
                picture.convert_precision(Gimp.Precision.U8_NON_LINEAR)
            Gimp.context_push()
            try:
                Gimp.context_set_background(Gegl.Color.new('white'))
                picture.flatten()
            finally:
                Gimp.context_pop()
            width, height = picture.get_width(), picture.get_height()
            scale = min(1.0, REFERENCE_SIDE / max(width, height))
            picture.scale(*(max(16, round(side * scale / 16) * 16) for side in (width, height)))
            name = 'reference-%d.png' % number
            self._save(picture, name)
            self.references.append(os.path.join(self.folder, name))
        finally:
            picture.delete()

    def _hide(self, copy, hidden):
        """Blurs shut what is to be taken away, so the model cannot draw it again."""
        width, height = self.size
        scale = min(1.0, match_light.HIDDEN_SIZE / max(width, height))
        small_width, small_height = max(1, round(width * scale)), max(1, round(height * scale))
        area = Gegl.Rectangle.new(0, 0, width, height)
        hole = hidden.get_buffer().get(area, 1.0, MASK_FORMAT, Gegl.AbyssPolicy.NONE)
        copy.remove_channel(hidden)

        small = copy.duplicate()
        try:
            small.undo_disable()
            channel = Gimp.Channel.new(small, 'hole', width, height, 50, Gegl.Color.new('black'))
            small.insert_channel(channel, None, 0)
            channel.get_buffer().set(area, MASK_FORMAT, hole)
            channel.get_buffer().flush()
            small.scale(small_width, small_height)
            everything = Gegl.Rectangle.new(0, 0, small_width, small_height)
            pixels, known = (array.array('f', drawable.get_buffer().get(everything, 1.0, format_name,
                                                                        Gegl.AbyssPolicy.NONE))
                             for drawable, format_name in ((small.get_layers()[0], "R'G'B' float"),
                                                           (small.get_channels()[0], MASK_FORMAT)))
        finally:
            small.delete()

        blur = match_light.surroundings(pixels, known, small_width, small_height)
        if not blur:
            return
        cover = Gimp.Layer.new(copy, 'cover', small_width, small_height, Gimp.ImageType.RGB_IMAGE, 100,
                               Gimp.LayerMode.NORMAL)
        buffer = cover.get_buffer()
        buffer.set(Gegl.Rectangle.new(0, 0, small_width, small_height), "R'G'B' float", blur.tobytes())
        buffer.flush()
        copy.insert_layer(cover, None, 0)
        cover.scale(width, height, False)
        cover.set_offsets(0, 0)
        mask = cover.create_mask(Gimp.AddMaskType.BLACK)
        cover.add_mask(mask)
        buffer = mask.get_buffer()
        buffer.set(area, MASK_FORMAT, hole)
        buffer.flush()
        mask.update(0, 0, width, height)
        copy.merge_down(cover, Gimp.MergeType.CLIP_TO_BOTTOM_LAYER)

    def _save(self, image, name):
        if not Gimp.file_save(Gimp.RunMode.NONINTERACTIVE, image,
                              Gio.File.new_for_path(os.path.join(self.folder, name)), None):
            raise LocalAiError(_("The selected area could not be prepared."))

    def generate(self, filler, prompt, count, seed, progress):
        return filler.run(self.model, os.path.join(self.folder, 'picture.png'), os.path.join(self.folder, 'mask.png'),
                          self.size, prompt, count, seed, self.folder, progress, self.references)

    def _small(self, name, format_name):
        """One of the files, as small as match_light wants it."""
        image = Gimp.file_load(Gimp.RunMode.NONINTERACTIVE, Gio.File.new_for_path(os.path.join(self.folder, name)))
        try:
            layer = image.get_layers()[0]
            size = match_light.SIZE
            layer.scale(size, size, False)
            return array.array('f', layer.get_buffer().get(Gegl.Rectangle.new(0, 0, size, size), 1.0, format_name,
                                                           Gegl.AbyssPolicy.NONE))
        finally:
            image.delete()

    def _load(self, path):
        """The result as a layer of the image, with the light of what is around it."""
        file = Gio.File.new_for_path(path)
        photo, mask = self._small('picture.png', "R'G'B' float"), self._small('mask.png', "Y' float")
        drawn = self._small(os.path.basename(path), "R'G'B' float")
        fix = match_light.correction(photo, drawn, mask)
        if self.keeps_skin:
            fix = match_light.same_skin(photo, drawn, mask, fix)
        if not fix:
            return Gimp.file_load_layer(Gimp.RunMode.NONINTERACTIVE, self.image, file)
        image = Gimp.Image.new_with_precision(*self.size, Gimp.ImageBaseType.RGB, Gimp.Precision.FLOAT_NON_LINEAR)
        try:
            image.undo_disable()
            drawn = Gimp.file_load_layer(Gimp.RunMode.NONINTERACTIVE, image, file)
            if not drawn:
                return None
            image.insert_layer(drawn, None, 0)
            size = match_light.SIZE
            light = Gimp.Layer.new(image, 'light', size, size, Gimp.ImageType.RGB_IMAGE, 100, Gimp.LayerMode.ADDITION)
            light.set_blend_space(Gimp.LayerColorSpace.RGB_NON_LINEAR)
            pixels = light.get_buffer()
            pixels.set(Gegl.Rectangle.new(0, 0, size, size), "R'G'B' float", fix.tobytes())
            pixels.flush()
            image.insert_layer(light, None, 0)
            light.scale(*self.size, False)
            light.set_offsets(0, 0)
            return Gimp.Layer.new_from_drawable(image.merge_down(light, Gimp.MergeType.CLIP_TO_BOTTOM_LAYER),
                                                self.image)
        finally:
            image.delete()

    def finish(self, results, prompt):
        """Adds one layer for each result, only the first of them visible. Returns the layers."""
        image = self.image
        if not image.is_valid():
            raise LocalAiError(_("The image was closed."))
        name = prompt.strip() or _("Remove")
        layers = []
        image.undo_group_start()
        try:
            for number, path in enumerate(results, 1):
                layer = self._load(path)
                if not layer:
                    raise LocalAiError(_("The result could not be opened."))
                layer.set_name('%s: %s%s' % (_("AI Fill"), name[:60],
                                             ' (%d/%d)' % (number, len(results)) if len(results) > 1 else ''))
                layer.set_visible(number == 1)
                image.insert_layer(layer, None, len(layers))
                layer.scale(self.width, self.height, False)
                layer.set_offsets(self.x, self.y)
                mask = layer.create_mask(Gimp.AddMaskType.BLACK)
                layer.add_mask(mask)
                # Not through the shadow buffer, which is limited to what is selected by now.
                pixels = mask.get_buffer()
                pixels.set(Gegl.Rectangle.new(0, 0, self.width, self.height), MASK_FORMAT, self.mask)
                pixels.flush()
                mask.update(0, 0, self.width, self.height)
                layer.set_edit_mask(False)
                layer.attach_parasite(Gimp.Parasite.new(RESULT_PARASITE, 0, b'1'))      # not saved
                layers.append(layer)
            image.set_selected_layers(layers[:1])
        finally:
            image.undo_group_end()
            Gimp.displays_flush()
        return layers

    def close(self):
        if self.folder:
            shutil.rmtree(self.folder, ignore_errors=True)


def fill(image, prompt, count, seed, model='', ask=False, references=()):
    """Without a window: for the box on the picture, scripts and the MCP server.

    Never downloads, but with ask it lets the person do that if the model is missing.
    """
    model = model or fill_engine.pick_model(own_dir())
    if model not in fill_engine.MODELS:
        raise LocalAiError(_("The model must be one of: %s") % ', '.join(fill_engine.MODELS))
    if references and ask:
        # Only for this time, the model that was chosen stays the chosen one.
        model = fill_engine.model_for_references(own_dir(), model)
    Gimp.progress_init(_("AI Fill"))            # from here on it can be canceled
    names, size = fill_engine.missing(own_dir(), model)
    if names and ask:
        model = choose_model(model if references else None)
        if not model:
            raise Cancelled()
    elif names:
        raise LocalAiError(_("The image model is not on this computer yet (%.1f GB). Choose Edit > AI Fill "
                             "in GIMP once to download it.") % size)
    if references and not fill_engine.MODELS[model].edits:
        raise LocalAiError(_("This model cannot look at reference pictures. Choose %s.")
                           % fill_engine.MODELS[fill_engine.model_for_references(own_dir(), model)].title)
    if ask:
        count = ask_slow(count)
    job = Job(image, model, removing=not (prompt.strip() or references), references=references)
    try:
        Gimp.progress_init(_("AI Fill"))        # writing the files has moved it
        Gimp.progress_update(0.0)               # the time that is left is counted from here
        results = job.generate(fill_engine.Filler(own_dir()), prompt, count, seed, Gimp.progress_update)
        return job.finish(results, prompt)
    finally:
        job.close()


def need_model(model, ask):
    """For what only works with this one: lets the person download it, or says what is missing."""
    _names, size = fill_engine.missing(own_dir(), model)
    if size and ask:
        chosen = choose_model(model)
        if not chosen:
            raise Cancelled()
        if chosen != model:
            raise LocalAiError(_("This needs the model %s.") % fill_engine.MODELS[model].title)
    elif size:
        raise LocalAiError(_("The image model is not on this computer yet (%.1f GB). Choose Edit > AI Fill "
                             "in GIMP once to download it.") % size)


def slow_text(count=1, faces=1):
    """What to know before starting without a graphics card, None with one."""
    kind = fill_engine.computer(own_dir()).kind
    if kind == 'card':
        return None
    text = (_("This computer has only integrated graphics, not a dedicated NVIDIA or AMD graphics card.")
            if kind == 'integrated' else
            _("No graphics card that the AI can use was found, so the processor does all the work.")) + ' '
    text += _("The AI works here too, but it takes much longer: from some minutes to an hour or more, instead of "
              "seconds.")
    text += '\n\n' + _("You can start it now and go on working, or leave the computer alone. It stays awake until "
                       "the picture is ready. Keep a laptop plugged in.")
    memory = fill_engine.qe.ram_gb()
    if 0 < memory < 12:
        text += '\n\n' + _("Close other large programs first. This computer has %d GB of memory, and the AI needs "
                           "most of it.") % round(memory)
    if count > 1:
        text += '\n\n' + _("You asked for %d results. Each one takes this long.") % count
    if faces > 1:
        text += '\n\n' + _("There are %d faces, and each one takes this long. You can choose one of them above the "
                           "buttons.") % faces
    return text


def ask_slow(count=1, faces=1):
    """Tells the person how long it takes, until they don't want to hear it any more. Returns how many results."""
    text = slow_text(count, faces)
    seen = os.path.join(own_dir(), 'slow-seen')
    if not text or os.path.exists(seen) and count == faces == 1:
        return count
    gi.require_version('GimpUi', '3.0')
    gi.require_version('Gtk', '3.0')
    from gi.repository import GimpUi, Gtk
    GimpUi.init(PROC_NAME)
    dialog = GimpUi.Dialog(title=_("This Takes a While"), role='gimpcraft-ai-slow')
    window_parts.belong(dialog)
    dialog.add_button(_("_Cancel"), Gtk.ResponseType.CANCEL)
    if count > 1:
        dialog.add_button(_("Make _All %d") % count, Gtk.ResponseType.YES)
    dialog.add_button(_("Make _One") if count > 1 else _("_Start"), Gtk.ResponseType.OK)
    dialog.set_default_response(Gtk.ResponseType.OK)
    box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=12, border_width=12)
    dialog.get_content_area().add(box)
    box.add(Gtk.Label(label=text, xalign=0, wrap=True, max_width_chars=56))
    quiet = Gtk.CheckButton(label=_("_Don't show this again for one result"), use_underline=True)
    quiet.set_active(os.path.exists(seen))
    box.add(quiet)
    dialog.show_all()
    answer = dialog.run()
    if answer in (Gtk.ResponseType.OK, Gtk.ResponseType.YES):
        if quiet.get_active():
            with open(seen, 'w', encoding='ascii'):
                pass
        elif os.path.exists(seen):
            os.remove(seen)
    dialog.destroy()
    if answer not in (Gtk.ResponseType.OK, Gtk.ResponseType.YES):
        raise Cancelled()
    return count if answer == Gtk.ResponseType.YES else 1


def choose_model(suggested=None):
    """Lets the person choose a model, and downloads it if it is missing. None if they did not."""
    dialog = Dialog(None, suggested)
    dialog.run()
    return dialog.chosen


class Dialog:
    """GIMP is only called on the main thread; the model and downloads run on a worker thread.

    Without an image it is only for choosing the model.
    """

    def __init__(self, image, suggested=None):
        gi.require_version('GimpUi', '3.0')
        gi.require_version('Gtk', '3.0')
        from gi.repository import GimpUi, Gtk
        self.Gtk = Gtk
        GimpUi.init(PROC_NAME)
        self.image = image
        self.filler = fill_engine.Filler(own_dir())
        self.layers = []
        self.chosen = None
        self.busy = self.cancelled = False

        self.ready = _("_Generate") if image else _("_Use This Model")
        self.dialog = GimpUi.Dialog(title=_("AI Fill") if image else _("Model for AI Fill"), role=PROC_NAME)
        window_parts.belong(self.dialog)
        self.dialog.add_button(_("_Cancel"), Gtk.ResponseType.CANCEL)
        self.ok = self.dialog.add_button(self.ready, Gtk.ResponseType.OK)
        self.dialog.set_default_response(Gtk.ResponseType.OK)
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6, border_width=12)
        self.dialog.get_content_area().add(box)
        self.models = Gtk.ComboBoxText()
        row = Gtk.Box(spacing=6)
        row.add(Gtk.Label(label=_("_Model:"), use_underline=True, mnemonic_widget=self.models))
        row.pack_start(self.models, True, True, 0)
        box.add(row)
        self.entry = Gtk.Entry(width_chars=46, activates_default=True,
                               placeholder_text=_("What should be there? Leave empty to remove"))
        self.entry.set_no_show_all(not image)
        box.add(self.entry)
        self.references = []                    # paths
        self.reference_box = Gtk.Box(spacing=6, no_show_all=not image)
        self.reference_box.add(Gtk.Label(label=_("References:")))
        self.chips = Gtk.Box(spacing=6)
        self.reference_box.add(self.chips)
        self.add_reference = Gtk.Button(label=_("_Add Picture..."), use_underline=True)
        self.add_reference.set_tooltip_text(_("A picture of what to put there, or of how it should look"))
        self.add_reference.connect('clicked', self._choose_reference)
        self.reference_box.add(self.add_reference)
        box.add(self.reference_box)
        row = Gtk.Box(spacing=6, no_show_all=not image)
        self.count = Gtk.SpinButton.new_with_range(1, 4, 1)
        self.count.set_value(1 if fill_engine.is_slow(own_dir()) else 3)
        row.add(Gtk.Label(label=_("_Variations:"), use_underline=True, mnemonic_widget=self.count))
        row.add(self.count)
        box.add(row)
        self.status = Gtk.Label(xalign=0, wrap=True, max_width_chars=50)
        box.add(self.status)
        self.bar = Gtk.ProgressBar(no_show_all=True)
        box.add(self.bar)
        self.models.connect('changed', self._look)
        self._fill_list(suggested or fill_engine.pick_model(own_dir()))
        self.dialog.show_all()

    def _fill_list(self, chosen):
        """The models, with what each still has to download."""
        self.models.remove_all()
        for key, model in fill_engine.MODELS.items():
            size = fill_engine.missing(own_dir(), key)[1]
            self.models.append(key, '%s (%s)' % (_(model.title), _("%.1f GB to download") % size if size else
                                                 _("installed")))
        self.models.set_active_id(chosen)
        self._look()

    def _look(self, _combo=None):
        self.model = self.models.get_active_id()
        if not self.model:                      # while the list is being filled
            return
        names, size = fill_engine.missing(own_dir(), self.model)
        self.missing = bool(names)
        self.ok.set_label(_("_Download and Install") if names else self.ready)
        self.entry.set_sensitive(not names)
        self.count.set_sensitive(not names)
        self.reference_box.set_sensitive(not names and fill_engine.MODELS[self.model].edits)
        slow = slow_text()
        self.status.set_text((slow + '\n\n' if slow else '') + _(fill_engine.MODELS[self.model].about) + ' ' + (
            _("Everything it needs is downloaded and set up for you.") if names else
            _("Only the selected area changes. It runs on this computer and nothing is uploaded.")))

    def run(self):
        while True:
            answer = self.dialog.run()
            if answer != self.Gtk.ResponseType.OK:
                break
            if self.missing:
                self._work(lambda: fill_engine.download_missing(
                    own_dir(), self.model, self._show, lambda: self.cancelled), _("Downloading..."))
                if not self.error:
                    self._fill_list(self.model)
                    if not self.image:
                        self._choose()
                        break
            elif not self.image:
                self._choose()
                break
            elif self._generate():
                break
        self.dialog.destroy()
        return self.layers

    def _choose_reference(self, _button):
        chooser = self.Gtk.FileChooserNative.new(_("Reference Picture"), self.dialog,
                                                 self.Gtk.FileChooserAction.OPEN, _("_Add"), _("_Cancel"))
        pictures = self.Gtk.FileFilter()
        pictures.set_name(_("Pictures"))
        pictures.add_mime_type('image/*')
        chooser.add_filter(pictures)
        if chooser.run() == self.Gtk.ResponseType.ACCEPT and chooser.get_filename():
            self.references.append(chooser.get_filename())
            self._list_references()
        chooser.destroy()

    def _list_references(self):
        """A button for each, which takes it away."""
        for chip in self.chips.get_children():
            chip.destroy()
        for path in self.references:
            name = os.path.basename(path)
            chip = self.Gtk.Button(label='%s  \u2715' % (name if len(name) <= 24 else name[:21] + '...'))
            chip.set_tooltip_text(_("Remove %s") % name)
            chip.connect('clicked', self._remove_reference, path)
            self.chips.add(chip)
        self.chips.show_all()
        self.add_reference.set_visible(len(self.references) < fill_engine.MAX_REFERENCES)

    def _remove_reference(self, _button, path):
        self.references.remove(path)
        self._list_references()

    def _choose(self):
        fill_engine.save_choice(own_dir(), self.model)
        self.chosen = self.model

    def _generate(self):
        prompt, count = self.entry.get_text(), self.count.get_value_as_int()
        references = self.references if fill_engine.MODELS[self.model].edits else []
        try:
            job = Job(self.image, self.model, removing=not (prompt.strip() or references),
                      references=references)
        except LocalAiError as error:
            self.status.set_text(str(error))
            return False
        try:
            results = self._work(lambda: job.generate(self.filler, prompt, count, random.randrange(2 ** 31),
                                                      self._show), _("Generating..."))
            if self.error:
                return False
            self.layers = job.finish(results, prompt)
            fill_engine.save_choice(own_dir(), self.model)
            return True
        except LocalAiError as error:
            self.status.set_text(str(error))
            return False
        finally:
            job.close()

    def _show(self, fraction):
        GLib.idle_add(lambda: self.bar.set_fraction(min(1.0, fraction)) and False)

    def _work(self, task, text):
        """Runs task on a thread and keeps the window alive. Cancel stops it. Sets self.error."""
        answer = queue.Queue()
        loop = GLib.MainLoop()
        self.error, self.cancelled = '', False

        def work():
            try:
                answer.put((task(), ''))
            except Cancelled:
                answer.put((None, _("Stopped.")))
            except (LocalAiError, OSError, ValueError) as problem:
                answer.put((None, str(problem)))
            GLib.idle_add(loop.quit)

        def on_response(_dialog, _response):
            self.cancelled = True
            self.filler.stop()

        self.status.set_text(text)
        self.bar.set_fraction(0)
        self.bar.show()
        self.ok.set_sensitive(False)
        self.entry.set_sensitive(False)
        self.models.set_sensitive(False)
        self.reference_box.set_sensitive(False)
        handler = self.dialog.connect('response', on_response)
        thread = threading.Thread(target=work, daemon=True)
        thread.start()
        loop.run()
        thread.join()
        self.dialog.disconnect(handler)
        self.bar.hide()
        self.ok.set_sensitive(True)
        self.models.set_sensitive(True)
        self.entry.set_sensitive(not self.missing)
        self.reference_box.set_sensitive(not self.missing and fill_engine.MODELS[self.model].edits)
        result, self.error = answer.get()
        if self.error:
            self.status.set_text(self.error)
        return result


def run(procedure, run_mode, image, drawables, config, data):
    try:
        if run_mode == Gimp.RunMode.INTERACTIVE:
            if not Dialog(image).run():
                return procedure.new_return_values(Gimp.PDBStatusType.CANCEL, GLib.Error())
        elif config.get_property('window') == 'model':
            Gimp.progress_init(_("AI Fill"))    # it can be canceled
            choose_model()
        else:
            seed = config.get_property('seed')
            references = [line for line in config.get_property('references').splitlines() if line.strip()]
            fill(image, config.get_property('prompt'), config.get_property('variations'),
                 seed if seed >= 0 else random.randrange(2 ** 31), config.get_property('model'),
                 config.get_property('window') == 'ask', references)
    except Cancelled:
        return procedure.new_return_values(Gimp.PDBStatusType.CANCEL, GLib.Error())
    except (LocalAiError, OSError) as error:
        return procedure.new_return_values(Gimp.PDBStatusType.EXECUTION_ERROR,
                                           GLib.Error.new_literal(Gimp.PlugIn.error_quark(), str(error), 0))
    return procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())


def create_procedure(plug_in):
    procedure = Gimp.ImageProcedure.new(plug_in, PROC_NAME, Gimp.PDBProcType.PLUGIN, run, None)
    procedure.set_image_types('*')
    procedure.set_sensitivity_mask(Gimp.ProcedureSensitivityMask.DRAWABLE |
                                   Gimp.ProcedureSensitivityMask.DRAWABLES |
                                   Gimp.ProcedureSensitivityMask.NO_DRAWABLES)
    procedure.set_documentation(_("Fill the selection from a description, or remove what is in it"),
                                _("Runs an image model on this computer. The result is a new layer that covers "
                                  "only the selection; the other layers do not change."),
                                PROC_NAME)
    # Edit > AI Fill is the box on the picture.
    procedure.set_menu_label(_("AI Fill in a _Window..."))
    procedure.set_attribution('GIMPCraft', 'GIMPCraft', '2026')
    procedure.add_menu_path('<Image>/Edit')
    flags = GObject.ParamFlags.READWRITE
    procedure.add_string_argument('prompt', _("_Description"), _("What to put there; empty removes"), '', flags)
    procedure.add_string_argument('references', _("_References"),
                                  _("Picture files to take looks from, one in each line; only for %s")
                                  % ', '.join(key for key, model in fill_engine.MODELS.items() if model.edits),
                                  '', flags)
    procedure.add_int_argument('variations', _("_Variations"), _("Number of results"), 1, 4, 1, flags)
    procedure.add_int_argument('seed', _("_Seed"), _("The same seed gives the same result; -1 is random"),
                               -1, 2 ** 31 - 1, -1, flags)
    procedure.add_string_argument('model', _("_Model"), _("%s; empty is the one used last")
                                  % ', '.join(fill_engine.MODELS), '', flags)
    procedure.add_string_argument('window', _("_Window"), _("\"ask\" lets the person download the model if it is "
                                                            "missing, \"model\" only lets them choose one"),
                                  '', flags)
    return procedure
