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
"""AI Reimagine: draws a whole layer again, in another style or from a description.

exports: PROC_NAME, create_procedure()
used_by: local-ai.py, app/display/gimpreimaginebox.c (by the name of the procedure)
rules:   the layer itself is never changed, only hidden: every result is a new layer above it.
         RESULT_PARASITE and the names of the arguments are the same in gimpreimaginebox.c.
agent:   claude-opus-5-6 | anthropic | 2026-12-26 | ai reimagine | created
"""

import os
import random
import shutil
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
from qwen_engine import Cancelled, LocalAiError

def _(message): return GLib.dgettext(None, message)

PROC_NAME = 'python-fu-ai-reimagine'
RESULT_PARASITE = 'gimpcraft-ai-reimagine'  # the panel finds the results by it


def parse_ellipses(text):
    """"x,y,width,height;..." in pixels of the layer."""
    try:
        ellipses = [tuple(float(number) for number in part.split(',')) for part in text.split(';') if part.strip()]
    except ValueError:
        ellipses = [()]
    if any(len(ellipse) != 4 or min(ellipse[2:]) <= 0 for ellipse in ellipses):
        raise LocalAiError(_("The places to keep must be given as \"x,y,width,height;...\"."))
    return ellipses


class Job:
    """One layer. All of it uses GIMP (main thread), except for generate()."""

    def __init__(self, image, layer, model, keep):
        self.image = image
        self.layer = layer
        self.model = model
        self.keep = keep
        self.width, self.height = layer.get_width(), layer.get_height()
        self.size = fill_engine.whole_size(
            self.width, self.height, fill_engine.area_for(model, (), fill_engine.is_slow(ai_fill.own_dir())))
        self.base = self.folder = None
        try:
            self._render()
            os.makedirs(ai_fill.own_dir(), exist_ok=True)
            self.folder = tempfile.mkdtemp(prefix='fill-', dir=ai_fill.own_dir())
            self._export()
        except Exception:
            self.close()
            raise

    def _render(self):
        """The layer alone, as it looks with its mask and effects, in an image of its own."""
        image, layer = self.image, self.layer
        indexed = image.get_base_type() == Gimp.ImageBaseType.INDEXED
        self.base = Gimp.Image.new_with_precision(
            self.width, self.height, Gimp.ImageBaseType.RGB,
            Gimp.Precision.U8_NON_LINEAR if indexed else image.get_precision())
        self.base.undo_disable()
        if image.get_base_type() == Gimp.ImageBaseType.RGB:
            self.base.set_color_profile(image.get_effective_color_profile())
        copy = Gimp.Layer.new_from_drawable(layer, self.base)
        self.base.insert_layer(copy, None, 0)
        copy.set_offsets(0, 0)
        copy.set_visible(True)
        copy.set_opacity(100)
        copy.set_mode(Gimp.LayerMode.NORMAL)
        # Two layers, so that something is merged in any case.
        empty = Gimp.Layer.new(self.base, 'empty', self.width, self.height, Gimp.ImageType.RGBA_IMAGE, 100,
                               Gimp.LayerMode.NORMAL)
        self.base.insert_layer(empty, None, 1)
        self.render = self.base.merge_visible_layers(Gimp.MergeType.CLIP_TO_IMAGE)
        self.render.set_visible(True)
        self.shape = None
        if layer.has_alpha() or layer.get_mask() or layer.is_group() or layer.get_filters():
            self.shape = self.render.get_buffer().get(Gegl.Rectangle.new(0, 0, self.width, self.height), 1.0,
                                                      'A float', Gegl.AbyssPolicy.NONE)

    def _export(self):
        """Writes what the model gets to see."""
        copy = self.base.duplicate()
        try:
            copy.undo_disable()
            copy.convert_color_profile(Gimp.ColorProfile.new_rgb_srgb(),
                                       Gimp.ColorRenderingIntent.RELATIVE_COLORIMETRIC, True)
            if copy.get_precision() != Gimp.Precision.U8_NON_LINEAR:
                copy.convert_precision(Gimp.Precision.U8_NON_LINEAR)
            copy.scale(*self.size)
            if self.shape:
                # The colors go on around a cut-out shape. White there would become a white edge.
                around = copy.get_layers()[0].copy()
                copy.insert_layer(around, None, 1)
                blur = Gimp.DrawableFilter.new(around, 'gegl:gaussian-blur', '')
                blur.get_config().set_property('std-dev-x', 24.0)
                blur.get_config().set_property('std-dev-y', 24.0)
                around.merge_filter(blur)
                opaque = Gimp.DrawableFilter.new(around, 'gimp:threshold-alpha', '')
                opaque.get_config().set_property('value', 0.002)
                around.merge_filter(opaque)
            Gimp.context_push()
            try:
                Gimp.context_set_background(Gegl.Color.new('white'))
                copy.flatten()
            finally:
                Gimp.context_pop()
            if not Gimp.file_save(Gimp.RunMode.NONINTERACTIVE, copy, Gio.File.new_for_path(self._picture()), None):
                raise LocalAiError(_("The layer could not be prepared."))
        finally:
            copy.delete()

    def _picture(self):
        return os.path.join(self.folder, 'picture.png')

    def generate(self, filler, style, amount, prompt, count, seed, progress):
        return filler.reimagine(self.model, self._picture(), self.size, style, amount, prompt, count, seed,
                                self.folder, progress)

    def _finish_one(self, path):
        """The result in the size and the shape of the layer. Returns a layer of self.base."""
        base = self.base
        result = Gimp.file_load_layer(Gimp.RunMode.NONINTERACTIVE, base, Gio.File.new_for_path(path))
        if not result:
            raise LocalAiError(_("The result could not be opened."))
        base.insert_layer(result, None, 0)
        result.scale(self.width, self.height, False)
        result.set_offsets(0, 0)
        if not result.has_alpha():
            result.add_alpha()
        if self.keep:
            Gimp.Selection.none(base)
            for ellipse in self.keep:
                base.select_ellipse(Gimp.ChannelOps.ADD, *ellipse)
            Gimp.Selection.feather(base, max(2.0, 0.12 * min(min(ellipse[2:]) for ellipse in self.keep)))
            faces = self.render.copy()
            base.insert_layer(faces, None, 0)
            faces.set_visible(True)
            faces.add_mask(faces.create_mask(Gimp.AddMaskType.SELECTION))
            Gimp.Selection.none(base)
            result = base.merge_down(faces, Gimp.MergeType.CLIP_TO_BOTTOM_LAYER)
        if self.shape:
            mask = result.create_mask(Gimp.AddMaskType.BLACK)
            result.add_mask(mask)
            pixels = mask.get_buffer()
            pixels.set(Gegl.Rectangle.new(0, 0, self.width, self.height), ai_fill.MASK_FORMAT, self.shape)
            pixels.flush()
            mask.update(0, 0, self.width, self.height)
            result.remove_mask(Gimp.MaskApplyMode.APPLY)
        return result

    def finish(self, results, title):
        """Adds a layer for each result, only the first of them visible, and hides the original."""
        image, original = self.image, self.layer
        if not image.is_valid():
            raise LocalAiError(_("The image was closed."))
        if not original.is_valid():
            raise LocalAiError(_("The layer was deleted."))
        parent, position = original.get_parent(), image.get_item_position(original)
        _ok, x, y = original.get_offsets()
        layers = []
        image.undo_group_start()
        try:
            for number, path in enumerate(results, 1):
                done = self._finish_one(path)
                layer = Gimp.Layer.new_from_drawable(done, image)
                self.base.remove_layer(done)
                layer.set_name('%s%s: %s' % (_("Reimagined"),
                                             ' %d/%d' % (number, len(results)) if len(results) > 1 else '',
                                             title[:60]))
                layer.set_mode(original.get_mode())
                layer.set_opacity(original.get_opacity())
                layer.set_visible(number == 1)
                image.insert_layer(layer, parent, position + number - 1)
                layer.set_offsets(x, y)
                layer.attach_parasite(Gimp.Parasite.new(RESULT_PARASITE, 0, b'1'))      # not saved
                layers.append(layer)
            original.set_visible(False)
            image.set_selected_layers(layers[:1])
        finally:
            image.undo_group_end()
            Gimp.displays_flush()
        return layers

    def close(self):
        if self.base and self.base.is_valid():
            self.base.delete()
        if self.folder:
            shutil.rmtree(self.folder, ignore_errors=True)


def reimagine(image, layer, config):
    style, amount = config.get_property('style'), config.get_property('amount') or 'medium'
    prompt, seed = config.get_property('prompt').strip(), config.get_property('seed')
    model = config.get_property('model') or fill_engine.pick_model(ai_fill.own_dir())
    for value, choices, message in ((model, fill_engine.MODELS, _("The model must be one of: %s")),
                                    (style or 'fresh', fill_engine.STYLES, _("The style must be one of: %s")),
                                    (amount, fill_engine.MODELS[next(iter(fill_engine.MODELS))].amounts,
                                     _("The amount must be one of: %s"))):
        if value not in choices:
            raise LocalAiError(message % ', '.join(choices))
    if not style and not prompt:
        raise LocalAiError(_("Choose a style, or describe what you want."))
    keep = parse_ellipses(config.get_property('keep'))

    Gimp.progress_init(_("AI Reimagine"))       # from here on it can be canceled
    names, size = fill_engine.missing(ai_fill.own_dir(), model)
    if names and config.get_property('window') == 'ask':
        model = ai_fill.choose_model()
        if not model:
            raise Cancelled()
    elif names:
        raise LocalAiError(_("The image model is not on this computer yet (%.1f GB). Choose Edit > Optional "
                             "Features in GIMP to download it.") % size)
    count = config.get_property('variations')
    if config.get_property('window') == 'ask':
        count = ai_fill.ask_slow(count)
    job = Job(image, layer, model, keep)
    try:
        Gimp.progress_init(_("AI Reimagine"))
        Gimp.progress_update(0.0)               # the time that is left is counted from here
        results = job.generate(fill_engine.Filler(ai_fill.own_dir()), style, amount, prompt,
                               count, seed if seed >= 0 else random.randrange(2 ** 31),
                               Gimp.progress_update)
        job.finish(results, prompt or _(fill_engine.STYLES[style][0]))
    finally:
        job.close()


def run(procedure, run_mode, image, drawables, config, data):
    try:
        if len(drawables) != 1 or not isinstance(drawables[0], Gimp.Layer):
            raise LocalAiError(_("Choose one layer."))
        reimagine(image, drawables[0], config)
    except Cancelled:
        return procedure.new_return_values(Gimp.PDBStatusType.CANCEL, GLib.Error())
    except (LocalAiError, OSError) as error:
        return procedure.new_return_values(Gimp.PDBStatusType.EXECUTION_ERROR,
                                           GLib.Error.new_literal(Gimp.PlugIn.error_quark(), str(error), 0))
    return procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())


def create_procedure(plug_in):
    # Layer > AI Reimagine and Easy Mode have the controls, so this is in no menu.
    procedure = Gimp.ImageProcedure.new(plug_in, PROC_NAME, Gimp.PDBProcType.PLUGIN, run, None)
    procedure.set_image_types('*')
    procedure.set_sensitivity_mask(Gimp.ProcedureSensitivityMask.DRAWABLE)
    procedure.set_documentation(_("Draw a layer again in another style, or from a description"),
                                _("Runs an image model on this computer. The results are new layers above the "
                                  "layer, which is only hidden."),
                                PROC_NAME)
    procedure.set_attribution('GIMPCraft', 'GIMPCraft', '2026')
    flags = GObject.ParamFlags.READWRITE
    procedure.add_string_argument('style', _("_Style"), _("%s; empty for only the description")
                                  % ', '.join(fill_engine.STYLES), '', flags)
    procedure.add_string_argument('prompt', _("_Description"), _("What it should become"), '', flags)
    procedure.add_string_argument('amount', _("_Amount"), "little, medium, lot", 'medium', flags)
    procedure.add_string_argument('keep', _("_Keep"), _("Ellipses that stay as they are, in pixels of the layer: "
                                                        "\"x,y,width,height;...\""), '', flags)
    procedure.add_int_argument('variations', _("_Variations"), _("Number of results"), 1, 4, 1, flags)
    procedure.add_int_argument('seed', _("_Seed"), _("The same seed gives the same result; -1 is random"),
                               -1, 2 ** 31 - 1, -1, flags)
    procedure.add_string_argument('model', _("_Model"), _("%s; empty is the one used last")
                                  % ', '.join(fill_engine.MODELS), '', flags)
    procedure.add_string_argument('window', _("_Window"), _("\"ask\" lets the person download the model if it is "
                                                            "missing"), '', flags)
    return procedure
