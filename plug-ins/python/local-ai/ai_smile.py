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
"""AI Smile: a person smiles with teeth, or an animal with the teeth of a human.

exports: PROC_NAME, create_procedure()
used_by: local-ai.py, app/display/gimpaismile.c (by the name of the procedure)
rules:   the photo is not changed: the result is a new layer, which only covers what the AI has changed.
         RESULT_PARASITE and the names of the arguments are the same in gimpaismile.c.
         Nothing is drawn by hand: teeth without the cheeks and the eyes that belong to them look creepy.
agent:   claude-opus-5-6 | anthropic | 2026-12-29 | ai smile | created
"""

import os
import random
import tempfile

import gi
gi.require_version('Gimp', '3.0')
gi.require_version('Gegl', '0.4')
from gi.repository import Gegl
from gi.repository import Gimp
from gi.repository import Gio
from gi.repository import GLib
from gi.repository import GObject

import ai_fill
import fill_engine
import match_light
from qwen_engine import Cancelled, LocalAiError

def _(message): return GLib.dgettext(None, message)

PROC_NAME = 'python-fu-ai-smile'
RESULT_PARASITE = 'gimpcraft-ai-smile'
MODEL = 'flux'              # the others can't look at a face and keep it


def parse_areas(text):
    """[(x, y, width, height)] of "x,y,width,height;..." in pixels of the image."""
    areas = []
    for part in filter(str.strip, text.split(';')):
        try:
            area = tuple(float(number) for number in part.split(','))
        except ValueError:
            area = ()
        if len(area) != 4 or min(area[2:]) <= 0:
            raise LocalAiError(_("Where the faces are must be given as \"x,y,width,height;...\"."))
        areas.append(area)
    return areas


class Job(ai_fill.Job):
    """One face. generate() can run on any thread, the rest uses GIMP."""

    keeps_skin = True

    def __init__(self, image, area):
        self.image = image
        self.folder = None
        self.face = area
        self.x, self.y, self.width, self.height, *self.size = fill_engine.face_crop(
            area, image.get_width(), image.get_height(), fill_engine.is_slow(ai_fill.own_dir()))
        os.makedirs(ai_fill.own_dir(), exist_ok=True)
        self.folder = tempfile.mkdtemp(prefix='fill-', dir=ai_fill.own_dir())
        try:
            self._export()
        except Exception:
            self.close()
            raise

    def _old(self, image):
        """The smiles which are there already for this place: the next one starts from the photo again."""
        return [layer for layer in image.get_layers() if layer.get_parasite(RESULT_PARASITE) and
                (layer.get_offsets()[1:], layer.get_width(), layer.get_height()) ==
                ((self.x, self.y), self.width, self.height)]

    def _export(self):
        copy = self.image.duplicate()
        try:
            copy.undo_disable()
            for layer in self._old(copy):
                layer.set_visible(False)
            if copy.get_base_type() != Gimp.ImageBaseType.RGB:
                copy.convert_rgb()
            copy.convert_color_profile(Gimp.ColorProfile.new_rgb_srgb(),
                                       Gimp.ColorRenderingIntent.RELATIVE_COLORIMETRIC, True)
            if copy.get_precision() != Gimp.Precision.U8_NON_LINEAR:
                copy.convert_precision(Gimp.Precision.U8_NON_LINEAR)
            Gimp.Selection.none(copy)
            copy.crop(self.width, self.height, self.x, self.y)
            copy.scale(*self.size)
            Gimp.context_push()
            try:
                Gimp.context_set_background(Gegl.Color.new('white'))
                copy.flatten()
            finally:
                Gimp.context_pop()
            self._save(copy, 'picture.png')
        finally:
            copy.delete()

    def generate(self, filler, who, how, seed, progress):
        return filler.smile(os.path.join(self.folder, 'picture.png'), self.size, who, how, seed, self.folder, progress)

    def _write_mask(self, path, person):
        """mask.png: where the AI has changed something. All else stays as sharp as it is in the photo."""
        size = match_light.SIZE
        around = None
        if person:
            x, y, width, height = self.face
            around = ((x + width / 2 - self.x) / self.width, (y + height / 2 - self.y) / self.height,
                      width / 2 / self.width, height / 2 / self.height)
        pixels = match_light.changed(self._small('picture.png', "R'G'B' float"),
                                     self._small(os.path.basename(path), "R'G'B' float"), around)
        if not pixels:
            raise LocalAiError(_("The AI did not change anything. Try again."))
        mask = Gimp.Image.new(size, size, Gimp.ImageBaseType.GRAY)
        try:
            layer = Gimp.Layer.new(mask, 'mask', size, size, Gimp.ImageType.GRAY_IMAGE, 100, Gimp.LayerMode.NORMAL)
            buffer = layer.get_buffer()
            buffer.set(Gegl.Rectangle.new(0, 0, size, size), "Y' float", pixels.tobytes())
            buffer.flush()
            mask.insert_layer(layer, None, 0)
            self._save(mask, 'mask.png')
            layer.scale(self.width, self.height, False)
            return layer.get_buffer().get(Gegl.Rectangle.new(0, 0, self.width, self.height), 1.0, "Y' float",
                                          Gegl.AbyssPolicy.NONE)
        finally:
            mask.delete()

    def finish(self, path, person):
        """Adds the layer. Returns it."""
        image = self.image
        if not image.is_valid():
            raise LocalAiError(_("The image was closed."))
        shape = self._write_mask(path, person)
        image.undo_group_start()
        try:
            layer = self._load(path)
            if not layer:
                raise LocalAiError(_("The result could not be opened."))
            for old in self._old(image):
                old.set_visible(False)
            layer.set_name(_("Smile"))
            image.insert_layer(layer, None, 0)
            layer.scale(self.width, self.height, False)
            layer.set_offsets(self.x, self.y)
            mask = layer.create_mask(Gimp.AddMaskType.BLACK)
            layer.add_mask(mask)
            pixels = mask.get_buffer()
            pixels.set(Gegl.Rectangle.new(0, 0, self.width, self.height), "Y' float", shape)
            pixels.flush()
            mask.update(0, 0, self.width, self.height)
            layer.set_edit_mask(False)
            layer.attach_parasite(Gimp.Parasite.new(
                RESULT_PARASITE, Gimp.PARASITE_PERSISTENT | Gimp.PARASITE_UNDOABLE, b'1'))
            image.set_selected_layers([layer])
        finally:
            image.undo_group_end()
            Gimp.displays_flush()
        return layer


def smile(image, config):
    who, how, seed = config.get_property('who'), config.get_property('how'), config.get_property('seed')
    if who not in fill_engine.SMILES:
        raise LocalAiError(_("Who smiles must be one of: %s") % ', '.join(fill_engine.SMILES))
    if how not in fill_engine.SMILES[who]:
        raise LocalAiError(_("The smile must be one of: %s") % ', '.join(fill_engine.SMILES[who]))
    areas = parse_areas(config.get_property('areas'))
    if not areas:
        _ok, chosen, x1, y1, x2, y2 = Gimp.Selection.bounds(image)
        areas = [(x1, y1, x2 - x1, y2 - y1) if chosen else (0, 0, image.get_width(), image.get_height())]

    Gimp.progress_init(_("AI Smile"))           # from here on it can be canceled
    ai_fill.need_model(MODEL, config.get_property('window') == 'ask')
    if config.get_property('window') == 'ask':
        ai_fill.ask_slow(faces=len(areas))
    jobs, results = [], []
    try:
        # All of them see the photo as it is now, and appear together.
        for area in areas:
            jobs.append(Job(image, area))
        Gimp.progress_init(_("AI Smile"))
        Gimp.progress_update(0.0)               # the time that is left is counted from here
        filler = fill_engine.Filler(ai_fill.own_dir())
        for done, job in enumerate(jobs):
            results += job.generate(filler, who, how, seed if seed >= 0 else random.randrange(2 ** 31),
                                    lambda part, done=done: part and Gimp.progress_update((done + part) / len(jobs)))
        image.undo_group_start()
        try:
            for job, result in zip(jobs, results):
                job.finish(result, who == 'person')
        finally:
            image.undo_group_end()
    finally:
        for job in jobs:
            job.close()


def run(procedure, run_mode, image, drawables, config, data):
    try:
        smile(image, config)
    except Cancelled:
        return procedure.new_return_values(Gimp.PDBStatusType.CANCEL, GLib.Error())
    except (LocalAiError, OSError) as error:
        return procedure.new_return_values(Gimp.PDBStatusType.EXECUTION_ERROR,
                                           GLib.Error.new_literal(Gimp.PlugIn.error_quark(), str(error), 0))
    return procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())


def create_procedure(plug_in):
    # The Faces page of Easy Mode has the buttons, so this is in no menu.
    procedure = Gimp.ImageProcedure.new(plug_in, PROC_NAME, Gimp.PDBProcType.PLUGIN, run, None)
    procedure.set_image_types('*')
    procedure.set_sensitivity_mask(Gimp.ProcedureSensitivityMask.DRAWABLE |
                                   Gimp.ProcedureSensitivityMask.DRAWABLES |
                                   Gimp.ProcedureSensitivityMask.NO_DRAWABLES)
    procedure.set_documentation(_("Make a person smile, or an animal with the teeth of a human"),
                                _("Runs an image model on this computer. The result is a new layer that covers "
                                  "only the face; the other layers do not change."),
                                PROC_NAME)
    procedure.set_attribution('GIMPCraft', 'GIMPCraft', '2026')
    flags = GObject.ParamFlags.READWRITE
    procedure.add_string_argument('who', _("_Who"), ', '.join(fill_engine.SMILES), 'person', flags)
    procedure.add_string_argument('how', _("_How"), ', '.join(fill_engine.SMILES['person']), 'big', flags)
    procedure.add_string_argument('areas', _("_Areas"), _("Where the faces are: \"x,y,width,height;...\" in pixels; "
                                                          "empty is the selection, or the whole picture"), '', flags)
    procedure.add_int_argument('seed', _("_Seed"), _("The same seed gives the same result; -1 is random"),
                               -1, 2 ** 31 - 1, -1, flags)
    procedure.add_string_argument('window', _("_Window"), _("\"ask\" lets the person download the model if it is "
                                                            "missing"), '', flags)
    return procedure
