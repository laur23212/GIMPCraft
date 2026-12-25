#!/usr/bin/env python3
#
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

"""process-photos.py — The same edit for a whole folder of photos.

exports: the procedure "plug-in-process-photos"
used_by: menus (File > Process Many Photos), app/display/gimpeasypanel.c
related: app/core/gimpimage-auto-edit.c — get_values() has the same math as
         gimp_photo_stats_get() and gimp_auto_edit_get_values(), change both
rules:   The originals are never written to. One photo that fails does not stop
         the others.
agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
"""

import math
import os
import struct
import sys

import gi
gi.require_version('Gimp', '3.0')
from gi.repository import Gimp
gi.require_version('Gegl', '0.4')
from gi.repository import Gegl
from gi.repository import Gio
from gi.repository import GLib
from gi.repository import GObject

def N_(message): return message
def _(message): return GLib.dgettext(None, message)

PROC_NAME = 'plug-in-process-photos'

EXTENSIONS = ('.jpg', '.jpeg', '.png', '.webp', '.tif', '.tiff', '.heic',
              '.heif', '.bmp', '.avif', '.jxl', '.xcf', '.psd')

VALUES = ('exposure', 'contrast', 'highlights', 'shadows', 'whites', 'blacks',
          'temperature', 'tint', 'vibrance', 'saturation', 'clarity', 'dehaze',
          'even-light')

# name: (label, tone, balance, what is added to each of VALUES)
EDITS = {
    'natural':   (N_("Natural"),   1.0,  1.0, (0, 6, 0, 0, 0, 0, 0, 0, 8, 0, 8, 0, 0)),
    'people':    (N_("People"),    0.9,  0.8, (0.12, 0, -15, 18, 0, 6, 7, 2, 10, -4, -14, 0, 0)),
    'landscape': (N_("Landscape"), 1.0,  0.8, (0, 12, -35, 22, 8, -8, 3, 0, 34, 4, 32, 22, 0)),
    'food':      (N_("Food"),      1.0,  0.9, (0.18, 12, -10, 16, 8, -4, 8, 3, 26, 6, 16, 0, 0)),
    'night':     (N_("Night"),     0.55, 0.5, (0.25, 10, -55, 34, 0, -14, -4, 0, 14, 0, 14, 8, 0)),
    'punchy':    (N_("Punchy"),    1.0,  0.8, (0.05, 34, -12, 10, 12, -20, 0, 0, 30, 10, 26, 6, 0)),
    'product':   (N_("Product"),   1.0,  1.3, (0.30, 10, 0, 14, 34, -4, 0, 0, 6, 0, 14, 0, 0)),
    'old-photo': (N_("Old photo"), 1.25, 1.5, (0, 16, 0, 0, 0, 0, 0, 0, 22, 8, 12, 0, 0)),
    'document':  (N_("Document"),  0.0,  0.0, (0, 60, 0, 0, 80, -70, 0, 0, 0, -100, 0, 0, 100)),
}


def clamp(value, low, high):
    return max(low, min(high, value))


def get_values(edit, pixels):
    """What to set for a photo. pixels: (r, g, b) from 0 to 1, of a small copy."""
    _label, tone, balance, add = EDITS[edit]
    light, least = [], []
    strong = red = green = total = 0.0
    n_gray = 0

    for r, g, b in pixels:
        most, min_ = max(r, g, b), min(r, g, b)
        y = 0.2126 * r + 0.7152 * g + 0.0722 * b
        light.append(y)
        least.append(min_)
        strong += most - min_
        if most - min_ < 0.22 and y > 0.15 and most < 0.97:
            red += r - b
            green += g - 0.5 * (r + b)
            total += y
            n_gray += 1

    n = len(light)
    if n == 0:
        return dict.fromkeys(VALUES, 0.0)

    light.sort()
    least.sort()
    warm = red / total if n_gray > n // 6 and total else 0.0
    greenish = green / total if n_gray > n // 6 and total else 0.0

    v = dict.fromkeys(VALUES, 0.0)
    middle = clamp(light[n // 2], 0.02, 0.98)

    if middle < 0.42:
        goal = middle + 0.6 * (0.45 - middle)
        v['exposure'] = min(2.2, 2.2 * math.log2(math.log(1 - goal) / math.log(1 - middle)))
    elif middle > 0.64:
        goal = middle + 0.4 * (0.58 - middle)
        v['exposure'] = max(-0.8, 2.2 * math.log2(goal / middle))

    dark = light[n // 20]
    if dark < 0.12:
        v['shadows'] = (0.12 - dark) / 0.12 * 30
    bright = light[n * 19 // 20]
    if bright > 0.88:
        v['highlights'] = (bright - 0.88) / 0.12 * -40

    white = light[n - 1 - n // 100]
    if v['exposure'] > 0:
        white = 1 - (1 - min(white, 1.0)) ** (2 ** (v['exposure'] / 2.2))
    else:
        white *= 2 ** (v['exposure'] / 2.2)
    if 0.05 < white < 0.94:
        v['whites'] = min((1 - white / 0.96) / 0.25, 0.9) * 80

    if light[n // 100] > 0.04:
        v['blacks'] = min((light[n // 100] - 0.03) / 0.15, 1.0) * -75
    if least[n // 10] > 0.24:
        v['dehaze'] = min((least[n // 10] - 0.22) * 110, 35.0)
    v['vibrance'] = clamp(22 - strong / n * 70, 0, 18)

    for key in VALUES:
        v[key] *= tone

    v['temperature'] = clamp(warm / 0.42 * -65, -45, 45) * balance
    v['tint'] = clamp(greenish / 0.16 * 60, -45, 45) * balance

    for key, more in zip(VALUES, add):
        limit = 5.0 if key == 'exposure' else 100.0
        v[key] = clamp(v[key] + more, -limit, limit)

    return v


def read_small(drawable, size=200):
    """The colors of a small copy, without what is transparent."""
    width, height = drawable.get_width(), drawable.get_height()
    scale = min(1.0, size / max(width, height))
    w, h = max(1, int(width * scale)), max(1, int(height * scale))
    data = drawable.get_buffer().get(Gegl.Rectangle.new(0, 0, w, h), scale,
                                     "R'G'B'A float", Gegl.AbyssPolicy.CLAMP)
    pixels = []
    for r, g, b, a in struct.iter_unpack('4f', bytes(data)):
        if a >= 0.5:
            pixels.append((clamp(r, 0, 1), clamp(g, 0, 1), clamp(b, 0, 1)))
    return pixels


def apply_filter(drawable, operation, settings):
    effect = Gimp.DrawableFilter.new(drawable, operation, "")
    config = effect.get_config()
    for key, value in settings.items():
        config.set_property(key, value)
    drawable.merge_filter(effect)


def sign(image, text):
    """The text in the corner at the bottom right, readable on any photo."""
    size = max(10, min(image.get_width(), image.get_height()) * 0.032)
    layer = Gimp.TextLayer.new(image, text, Gimp.context_get_font(), size,
                               Gimp.Unit.pixel())
    image.insert_layer(layer, None, 0)
    layer.set_color(Gegl.Color.new('white'))
    layer.set_opacity(75.0)
    layer.set_offsets(int(image.get_width() - layer.get_width() - size),
                      int(image.get_height() - layer.get_height() - size * 0.8))
    apply_filter(layer, 'gegl:dropshadow',
                 {'x': size * 0.04, 'y': size * 0.04, 'radius': size * 0.12,
                  'opacity': 0.8})


def find_output(folder, name, extension):
    """A file that does not exist yet."""
    base = os.path.splitext(name)[0]
    path = os.path.join(folder, base + extension)
    number = 2
    while os.path.exists(path):
        path = os.path.join(folder, '%s-%d%s' % (base, number, extension))
        number += 1
    return path


def process_one(path, output, settings):
    image = Gimp.file_load(Gimp.RunMode.NONINTERACTIVE, Gio.File.new_for_path(path))
    if image is None:
        raise RuntimeError(Gimp.get_pdb().get_last_error() or _("It could not be opened"))
    try:
        image.undo_disable()
        if image.get_base_type() != Gimp.ImageBaseType.RGB:
            image.convert_rgb()

        layer = image.merge_visible_layers(Gimp.MergeType.CLIP_TO_IMAGE)

        size = settings['size']
        width, height = image.get_width(), image.get_height()
        if size and max(width, height) > size:
            scale = size / max(width, height)
            Gimp.context_push()
            Gimp.context_set_interpolation(Gimp.InterpolationType.NOHALO)
            image.scale(max(1, round(width * scale)), max(1, round(height * scale)))
            Gimp.context_pop()

        if settings['edit'] != 'none':
            apply_filter(layer, 'gimp:light-color',
                         get_values(settings['edit'], read_small(layer)))
        if settings['table']:
            apply_filter(layer, 'gimp:color-lookup', {'table': settings['table']})
        if settings['text']:
            sign(image, settings['text'])

        extension = settings['format']
        if extension == 'same':
            extension = os.path.splitext(path)[1].lower()
            if extension not in ('.jpg', '.jpeg', '.png', '.webp', '.tif', '.tiff'):
                extension = '.jpg'
        else:
            extension = '.' + extension

        # these can't be transparent
        if extension in ('.jpg', '.jpeg'):
            Gimp.context_push()
            Gimp.context_set_background(Gegl.Color.new('white'))
            image.flatten()
            Gimp.context_pop()

        target = Gio.File.new_for_path(find_output(output, os.path.basename(path),
                                                   extension))
        export(image, target, extension, settings['quality'])
    finally:
        image.delete()


def export(image, target, extension, quality):
    name = {'.jpg': 'file-jpeg-export', '.jpeg': 'file-jpeg-export',
            '.webp': 'file-webp-export'}.get(extension)
    procedure = Gimp.get_pdb().lookup_procedure(name) if name else None

    if procedure is None:
        if not Gimp.file_save(Gimp.RunMode.NONINTERACTIVE, image, target, None):
            raise RuntimeError(Gimp.get_pdb().get_last_error() or _("It could not be saved"))
        return

    config = procedure.create_config()
    config.set_property('run-mode', Gimp.RunMode.NONINTERACTIVE)
    config.set_property('image', image)
    config.set_property('file', target)
    # JPEG goes from 0 to 1, WebP from 0 to 100
    config.set_property('quality', quality / 100.0 if extension != '.webp' else float(quality))
    result = procedure.run(config)
    if result.index(0) != Gimp.PDBStatusType.SUCCESS:
        raise RuntimeError(Gimp.get_pdb().get_last_error() or _("It could not be saved"))


def fail(procedure, text):
    return procedure.new_return_values(Gimp.PDBStatusType.EXECUTION_ERROR,
                                       GLib.Error(text))


def run(procedure, config, data):
    run_mode = config.get_property('run-mode')

    if run_mode == Gimp.RunMode.INTERACTIVE:
        gi.require_version('GimpUi', '3.0')
        from gi.repository import GimpUi

        GimpUi.init(PROC_NAME)
        dialog = GimpUi.ProcedureDialog(procedure=procedure, config=config)
        dialog.fill(['source', 'output', 'edit', 'lookup', 'size', 'text',
                     'format', 'quality'])
        accepted = dialog.run()
        dialog.destroy()
        if not accepted:
            return procedure.new_return_values(Gimp.PDBStatusType.CANCEL, GLib.Error())

    source = config.get_property('source')
    output = config.get_property('output')
    source = source.get_path() if source else None
    if not source or not os.path.isdir(source):
        return fail(procedure, _("Choose the folder with your photos."))

    output = output.get_path() if output else None
    if not output:
        output = os.path.join(source, 'GIMPCraft')

    # nothing is ever replaced, but copies between the originals are confusing
    if os.path.realpath(output) == os.path.realpath(source):
        output = os.path.join(source, 'GIMPCraft')

    table = None
    lookup = config.get_property('lookup')
    if lookup and lookup.get_path():
        try:
            with open(lookup.get_path(), encoding='utf-8', errors='replace') as file:
                table = file.read(64 * 1024 * 1024)
        except OSError as error:
            return fail(procedure, str(error))
        if 'LUT_' not in table:
            return fail(procedure, _("This is not a complete .cube file"))

    names = sorted(name for name in os.listdir(source)
                   if name.lower().endswith(EXTENSIONS) and not name.startswith('.'))
    if not names:
        return fail(procedure, _("There are no photos in this folder."))

    try:
        os.makedirs(output, exist_ok=True)
    except OSError as error:
        return fail(procedure, str(error))

    settings = {
        'edit':    config.get_property('edit'),
        'table':   table,
        'size':    config.get_property('size'),
        'text':    (config.get_property('text') or '').strip(),
        'format':  config.get_property('format'),
        'quality': config.get_property('quality'),
    }

    errors = []
    Gimp.progress_init(_("Processing photos"))
    for i, name in enumerate(names):
        Gimp.progress_set_text('%d / %d  %s' % (i + 1, len(names), name))
        Gimp.progress_update(i / len(names))
        try:
            process_one(os.path.join(source, name), output, settings)
        except Exception as error:
            errors.append('%s: %s' % (name, error))
    Gimp.progress_end()

    text = _("{done} of {all} photos are ready in {folder}").format(
        done=len(names) - len(errors), all=len(names), folder=output)
    if errors:
        text += '\n\n' + '\n'.join(errors[:10])
    if len(errors) == len(names):
        return fail(procedure, text)
    Gimp.message(text)

    return procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())


class ProcessPhotos(Gimp.PlugIn):
    def do_set_i18n(self, procname):
        return True, 'gimp30-python', None

    def do_query_procedures(self):
        return [PROC_NAME]

    def do_create_procedure(self, name):
        procedure = Gimp.Procedure.new(self, name, Gimp.PDBProcType.PLUGIN, run, None)
        procedure.set_documentation(
            _("Give a whole folder of photos the same edit, size and signature"),
            _("Opens every photo of a folder, improves it, resizes it, signs it "
              "and saves a copy in another folder. The originals stay as they "
              "are."),
            name)
        procedure.set_menu_label(_("_Process Many Photos..."))
        procedure.set_attribution("GIMPCraft", "GIMPCraft", "2026")
        procedure.add_menu_path('<Image>/File/[Export]')

        flags = GObject.ParamFlags.READWRITE
        procedure.add_enum_argument("run-mode", _("Run mode"), _("The run mode"),
                                    Gimp.RunMode, Gimp.RunMode.INTERACTIVE, flags)
        procedure.add_file_argument("source", _("_Photos in"),
                                    _("The folder with the photos"),
                                    Gimp.FileChooserAction.SELECT_FOLDER,
                                    False, None, flags)
        procedure.add_file_argument("output", _("Save _copies in"),
                                    _("Without one, a new folder is made next to "
                                      "the photos"),
                                    Gimp.FileChooserAction.SELECT_FOLDER,
                                    True, None, flags)

        edits = Gimp.Choice.new()
        edits.add('none', 0, _("Leave as it is"), "")
        for i, (nick, edit) in enumerate(EDITS.items()):
            edits.add(nick, i + 1, _(edit[0]), "")
        procedure.add_choice_argument("edit", _("_Improve"),
                                      _("Each photo is improved on its own"),
                                      edits, 'natural', flags)
        procedure.add_file_argument("lookup", _("Color _grade"),
                                    _("A .cube file, for the same look everywhere"),
                                    Gimp.FileChooserAction.OPEN, True, None, flags)
        procedure.add_int_argument("size", _("Longest _side"),
                                   _("In pixels, larger photos are made smaller. "
                                     "0 keeps the size"),
                                   0, 30000, 0, flags)
        procedure.add_string_argument("text", _("_Signature"),
                                      _("Written in the corner, for example your "
                                        "name"),
                                      "", flags)

        formats = Gimp.Choice.new()
        formats.add('same', 0, _("The same as before"), "")
        formats.add('jpg', 1, "JPEG", "")
        formats.add('png', 2, "PNG", "")
        formats.add('webp', 3, "WebP", "")
        procedure.add_choice_argument("format", _("File _type"), _("File type"),
                                      formats, 'same', flags)
        procedure.add_int_argument("quality", _("_Quality"),
                                   _("For JPEG and WebP"), 1, 100, 90, flags)

        return procedure


Gimp.main(ProcessPhotos.__gtype__, sys.argv)
