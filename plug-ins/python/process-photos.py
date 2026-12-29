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

exports: the procedures "plug-in-process-photos" and "plug-in-logo-on-photos"
used_by: menus (File > Process Many Photos), app/display/gimpeasypanel.c
related: app/core/gimpimage-auto-edit.c — get_values() has the same math as
         gimp_photo_stats_get() and gimp_auto_edit_get_values(), change both
rules:   The originals are never written to. One photo that fails does not stop
         the others.
agent:   claude-opus-5-6 | anthropic | 2026-12-25 | pro and easy tools | created
         claude-opus-5-6 | anthropic | 2026-12-29 | logo on photos | the window
"""

import json
import math
import os
import struct
import sys

import gi
gi.require_version('Gdk', '3.0')
gi.require_version('GdkPixbuf', '2.0')
gi.require_version('Gimp', '3.0')
gi.require_version('Gtk', '3.0')
from gi.repository import Gimp
gi.require_version('Gegl', '0.4')
from gi.repository import Gegl
from gi.repository import Gio
from gi.repository import GLib
from gi.repository import GObject

def N_(message): return message
def _(message): return GLib.dgettext(None, message)

PROC_NAME = 'plug-in-process-photos'
LOGO_PROC = 'plug-in-logo-on-photos'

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


class Logo:
    """A logo, and where it is in every photo. The window draws with the same code, so it shows what is saved.

    x, y: where its middle can be, from 0 to 1. size: its longer side, compared to the shorter one of the photo.
    pattern: many of them, all over the photo, against theft.
    """

    def __init__(self, path, x=1.0, y=1.0, size=0.22, opacity=0.8, pattern=False, no_white=False):
        self.path, self.x, self.y, self.size = path, x, y, size
        self.opacity, self.pattern, self.no_white = opacity, pattern, no_white
        self.pixbuf = None

    def load(self):
        from gi.repository import GdkPixbuf
        try:
            pixbuf = GdkPixbuf.Pixbuf.new_from_file_at_size(self.path, 2000, 2000) \
                if self.path.lower().endswith('.svg') else GdkPixbuf.Pixbuf.new_from_file(self.path)
        except GLib.Error:
            image = Gimp.file_load(Gimp.RunMode.NONINTERACTIVE, Gio.File.new_for_path(self.path))
            if image is None:
                raise
            pixbuf = image.get_thumbnail(1024, 1024, Gimp.PixbufTransparency.KEEP_ALPHA)
            image.delete()
        self.pixbuf = self._without_white(pixbuf) if self.no_white else pixbuf

    @staticmethod
    def _without_white(pixbuf):
        from gi.repository import GdkPixbuf
        largest = max(pixbuf.get_width(), pixbuf.get_height())
        if largest > 900:
            pixbuf = pixbuf.scale_simple(max(1, pixbuf.get_width() * 900 // largest),
                                         max(1, pixbuf.get_height() * 900 // largest),
                                         GdkPixbuf.InterpType.HYPER)
        pixbuf = pixbuf.add_alpha(False, 0, 0, 0)
        width, height, stride = pixbuf.get_width(), pixbuf.get_height(), pixbuf.get_rowstride()
        data = bytearray(pixbuf.get_pixels())
        for y in range(height):
            for i in range(y * stride, y * stride + 4 * width, 4):
                least = min(data[i], data[i + 1], data[i + 2])
                if least > 195:
                    data[i + 3] = data[i + 3] * (255 - least) // 60
        return GdkPixbuf.Pixbuf.new_from_bytes(GLib.Bytes.new(bytes(data)), GdkPixbuf.Colorspace.RGB,
                                               True, 8, width, height, stride)

    def is_opaque(self):
        return self.pixbuf is not None and not self.pixbuf.get_has_alpha()

    def has_white_corners(self):
        width, height, stride = self.pixbuf.get_width(), self.pixbuf.get_height(), self.pixbuf.get_rowstride()
        data, n = self.pixbuf.get_pixels(), self.pixbuf.get_n_channels()
        return all(min(data[y * stride + x * n:][:3]) > 235 for x in (0, width - 1) for y in (0, height - 1))

    def get_place(self, width, height):
        """Where one logo is in a photo of this size: x, y, width, height"""
        side = min(width, height)
        w, h = self.pixbuf.get_width(), self.pixbuf.get_height()
        scale = min(self.size * side / max(w, h), 0.96 * width / w, 0.96 * height / h)
        w, h = max(1, w * scale), max(1, h * scale)
        margin = min(0.04 * side, (width - w) / 2, (height - h) / 2)
        return (margin + self.x * (width - w - 2 * margin), margin + self.y * (height - h - 2 * margin), w, h)

    def draw(self, cr, width, height):
        """Onto a photo of this size, with cairo"""
        from gi.repository import Gdk, GdkPixbuf
        x, y, w, h = self.get_place(width, height)
        small = self.pixbuf.scale_simple(max(1, round(w)), max(1, round(h)), GdkPixbuf.InterpType.HYPER)
        cr.save()
        if not self.pattern:
            Gdk.cairo_set_source_pixbuf(cr, small, round(x), round(y))
            cr.paint_with_alpha(self.opacity)
        else:
            cr.translate(width / 2, height / 2)
            cr.rotate(-math.pi / 6)
            reach = math.hypot(width, height) / 2
            step_x, step_y = w * 1.45, h + max(h, w * 0.4) * 0.8
            rows, columns = math.ceil(reach / step_y) + 1, math.ceil(reach / step_x) + 1
            for row in range(-rows, rows + 1):
                for column in range(-columns, columns + 1):
                    Gdk.cairo_set_source_pixbuf(cr, small, (column + (row % 2) / 2) * step_x - w / 2, row * step_y - h / 2)
                    cr.paint_with_alpha(self.opacity)
        cr.restore()

    def add_to(self, image):
        """As a layer of its own"""
        import cairo
        from gi.repository import Gdk, GdkPixbuf
        width, height = image.get_width(), image.get_height()
        if self.pattern:
            surface = cairo.ImageSurface(cairo.FORMAT_ARGB32, width, height)
            self.draw(cairo.Context(surface), width, height)
            surface.flush()
            pixbuf, x, y, opacity = Gdk.pixbuf_get_from_surface(surface, 0, 0, width, height), 0, 0, 100.0
        else:
            x, y, w, h = self.get_place(width, height)
            pixbuf = self.pixbuf.scale_simple(max(1, round(w)), max(1, round(h)), GdkPixbuf.InterpType.HYPER)
            opacity = self.opacity * 100.0
        layer = Gimp.Layer.new_from_pixbuf(image, _("Logo"), pixbuf, opacity, Gimp.LayerMode.NORMAL, 0.0, 0.0)
        image.insert_layer(layer, None, 0)
        layer.set_offsets(round(x), round(y))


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
        # a photo that was taken upright is upright, or the logo would be on its side
        image.policy_rotate(False)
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
        if settings.get('logo'):
            settings['logo'].add_to(image)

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


PLACES = ('top-left', 'top', 'top-right', 'left', 'center', 'right', 'bottom-left', 'bottom', 'bottom-right')


def get_photos(paths):
    """The photos in this list, and those in its folders. Each only once."""
    found = []
    for path in paths:
        if os.path.isdir(path):
            inside = sorted(name for name in os.listdir(path)
                            if name.lower().endswith(EXTENSIONS) and not name.startswith('.'))
            found += [os.path.join(path, name) for name in inside]
        elif path.lower().endswith(EXTENSIONS):
            found.append(path)
    return list(dict.fromkeys(found))


class LogoWindow:
    """My logo on many photos: photos, logo, place, and one button."""

    def __init__(self):
        gi.require_version('GimpUi', '3.0')
        from gi.repository import Gdk, GdkPixbuf, GimpUi, Gtk
        self.Gdk, self.GdkPixbuf, self.Gtk = Gdk, GdkPixbuf, Gtk
        GimpUi.init(LOGO_PROC)

        self.photos, self.shown, self.photo = [], 0, None
        self.output, self.last_output = None, None
        self.working, self.stopped = False, False
        self.file = os.path.join(Gimp.directory(), 'logo-on-photos.json')
        self.logo = Logo('')
        self._read()

        self.window = Gtk.Window(title=_("My logo on many photos"), default_width=1040, default_height=790,
                                 window_position=Gtk.WindowPosition.CENTER)
        GimpUi.window_set_transient(self.window)
        self.window.connect('delete-event', self._close)
        line = Gtk.Box(spacing=16, margin=16)
        self.window.add(line)

        left = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
        line.pack_start(left, True, True, 0)
        self.area = Gtk.DrawingArea(hexpand=True, vexpand=True)
        self.area.set_size_request(460, 380)
        self.area.add_events(Gdk.EventMask.BUTTON_PRESS_MASK | Gdk.EventMask.BUTTON1_MOTION_MASK
                             | Gdk.EventMask.BUTTON_RELEASE_MASK)
        self.area.connect('draw', self._draw)
        self.area.connect('button-press-event', self._pressed)
        self.area.connect('motion-notify-event', self._dragged)
        left.pack_start(self.area, True, True, 0)
        self.steps = Gtk.Box(spacing=8, halign=Gtk.Align.CENTER)
        self.steps.pack_start(self._icon('go-previous', _("The photo before"), lambda: self._show(self.shown - 1)), False, False, 0)
        self.number = Gtk.Label()
        self.steps.pack_start(self.number, False, False, 0)
        self.steps.pack_start(self._icon('go-next', _("The next photo"), lambda: self._show(self.shown + 1)), False, False, 0)
        left.pack_start(self.steps, False, False, 0)

        scrolled = Gtk.ScrolledWindow(hscrollbar_policy=Gtk.PolicyType.NEVER)
        scrolled.set_size_request(320, -1)
        side = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8, margin_end=12)
        scrolled.add(side)
        right = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=12)
        right.pack_start(scrolled, True, True, 0)
        line.pack_start(right, False, False, 0)
        self.side = side

        side.pack_start(self._title(_("1. Your photos")), False, False, 0)
        buttons = Gtk.Box(spacing=6, homogeneous=True)
        buttons.pack_start(self._button(_("Choose Photos..."), self._choose_photos), True, True, 0)
        buttons.pack_start(self._button(_("A Whole Folder..."), self._choose_folder), True, True, 0)
        side.pack_start(buttons, False, False, 0)
        self.count = self._text('')
        side.pack_start(self.count, False, False, 0)

        side.pack_start(self._title(_("2. Your logo")), False, False, 0)
        self.logo_button = self._button(_("Choose Your Logo..."), self._choose_logo)
        self.logo_image = Gtk.Image()
        self.logo_button.set_image(self.logo_image)
        self.logo_button.set_always_show_image(True)
        self.logo_button.set_image_position(Gtk.PositionType.TOP)
        side.pack_start(self.logo_button, False, False, 0)
        self.no_white = Gtk.CheckButton(label=_("Make its white background transparent"), active=self.logo.no_white)
        self.no_white.connect('toggled', self._no_white_toggled)
        side.pack_start(self.no_white, False, False, 0)

        self.settings = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
        side.pack_start(self.settings, False, False, 0)
        self.settings.pack_start(self._title(_("3. Its place")), False, False, 0)
        self.settings.pack_start(self._text(_("Drag it in the photo, or click on a corner.")), False, False, 0)
        grid = Gtk.Grid(column_homogeneous=True, row_spacing=3, column_spacing=3, halign=Gtk.Align.CENTER)
        names = (_("Top left"), _("Top"), _("Top right"), _("Left"), _("Middle"), _("Right"),
                 _("Bottom left"), _("Bottom"), _("Bottom right"))
        self.places = []
        for i, name in enumerate(names):
            button = Gtk.ToggleButton(tooltip_text=name)
            button.set_size_request(46, 26)
            button.connect('toggled', self._place_toggled, i)
            grid.attach(button, i % 3, i // 3, 1, 1)
            self.places.append(button)
        self.settings.pack_start(grid, False, False, 0)
        self.pattern = Gtk.CheckButton(label=_("All over the photo, against theft"), active=self.logo.pattern)
        self.pattern.connect('toggled', self._pattern_toggled)
        self.settings.pack_start(self.pattern, False, False, 0)
        self.size = self._slider(_("Size"), 5, 90, self.logo.size * 100, lambda value: setattr(self.logo, 'size', value / 100))
        self.opacity = self._slider(_("How strong"), 10, 100, self.logo.opacity * 100,
                                    lambda value: setattr(self.logo, 'opacity', value / 100))

        self.folder = self._button('', self._choose_output)
        self.folder.set_tooltip_text(_("Where the copies are saved. Your photos stay as they are."))
        right.pack_start(self.folder, False, False, 0)
        self.bar = Gtk.ProgressBar(show_text=True, no_show_all=True)
        right.pack_start(self.bar, False, False, 0)
        self.note = self._text('')
        right.pack_start(self.note, False, False, 0)
        self.open = self._button(_("Open the Folder"), self._open_folder)
        self.open.set_no_show_all(True)
        right.pack_start(self.open, False, False, 0)
        self.go = self._button('', self._start)
        self.go.get_style_context().add_class('suggested-action')
        right.pack_start(self.go, False, False, 0)

        self.window.drag_dest_set(Gtk.DestDefaults.ALL, [], Gdk.DragAction.COPY)
        self.window.drag_dest_add_uri_targets()
        self.window.connect('drag-data-received', self._dropped)

        self._load_logo()
        self._update()
        self.window.show_all()

    # ---- Parts --------------------------------------------------------------

    def _title(self, text):
        label = self.Gtk.Label(label='<b>%s</b>' % GLib.markup_escape_text(text), use_markup=True, xalign=0, margin_top=6)
        return label

    def _text(self, text):
        return self.Gtk.Label(label=text, xalign=0, wrap=True, max_width_chars=36)

    def _button(self, text, func):
        button = self.Gtk.Button(label=text)
        button.connect('clicked', lambda _button: func())
        return button

    def _icon(self, name, text, func):
        button = self.Gtk.Button.new_from_icon_name(name, self.Gtk.IconSize.BUTTON)
        button.set_tooltip_text(text)
        button.connect('clicked', lambda _button: func())
        return button

    def _slider(self, title, low, high, value, func):
        self.settings.pack_start(self._text(title), False, False, 0)
        scale = self.Gtk.Scale.new_with_range(self.Gtk.Orientation.HORIZONTAL, low, high, 1)
        scale.set_value(value)
        scale.set_value_pos(self.Gtk.PositionType.RIGHT)
        scale.connect('format-value', lambda _scale, number: '%d %%' % number)
        scale.connect('value-changed', lambda _scale: (func(scale.get_value()), self.area.queue_draw()))
        self.settings.pack_start(scale, False, False, 0)
        return scale

    # ---- What was used the last time -----------------------------------------

    def _read(self):
        try:
            with open(self.file, encoding='utf-8') as file:
                saved = json.load(file)
            for key in ('path', 'x', 'y', 'size', 'opacity', 'pattern', 'no_white'):
                if key in saved and isinstance(saved[key], (type(getattr(self.logo, key)), int)):
                    setattr(self.logo, key, saved[key])
        except (OSError, ValueError, TypeError):
            pass

    def _write(self):
        try:
            with open(self.file, 'w', encoding='utf-8') as file:
                json.dump({key: getattr(self.logo, key) for key in
                           ('path', 'x', 'y', 'size', 'opacity', 'pattern', 'no_white')}, file)
        except OSError:
            pass

    # ---- Choosing ------------------------------------------------------------

    def _ask(self, title, action, button, several=False, name=None, patterns=()):
        Gtk = self.Gtk
        dialog = Gtk.FileChooserDialog(title=title, transient_for=self.window, modal=True, action=action)
        dialog.add_button(_("_Cancel"), Gtk.ResponseType.CANCEL)
        dialog.add_button(button, Gtk.ResponseType.ACCEPT).get_style_context().add_class('suggested-action')
        dialog.set_select_multiple(several)
        folder = GLib.get_user_special_dir(GLib.UserDirectory.DIRECTORY_PICTURES)
        if self.photos and not name == 'logo':
            folder = os.path.dirname(self.photos[0])
        elif name == 'logo' and self.logo.path:
            folder = os.path.dirname(self.logo.path)
        if folder:
            dialog.set_current_folder(folder)
        if patterns:
            kind = Gtk.FileFilter()
            kind.set_name(_("Pictures"))
            for ending in patterns:
                kind.add_pattern('*' + ending)
                kind.add_pattern('*' + ending.upper())
            dialog.add_filter(kind)
        paths = dialog.get_filenames() if dialog.run() == Gtk.ResponseType.ACCEPT else []
        dialog.destroy()
        return paths

    def _choose_photos(self):
        self._add(self._ask(_("Choose your photos. Hold Ctrl or Shift for several"), self.Gtk.FileChooserAction.OPEN,
                            _("_Add"), True, patterns=EXTENSIONS))

    def _choose_folder(self):
        self._add(self._ask(_("Choose the folder with your photos"), self.Gtk.FileChooserAction.SELECT_FOLDER, _("_Add"), True))

    def _choose_logo(self):
        paths = self._ask(_("Choose your logo"), self.Gtk.FileChooserAction.OPEN, _("_Open"), name='logo',
                          patterns=EXTENSIONS + ('.svg', '.gif'))
        if paths:
            self.logo.path = paths[0]
            self.logo.no_white = False
            self._load_logo()
            # a white box around a logo is never wanted
            if self.logo.is_opaque() and self.logo.has_white_corners():
                self.logo.no_white = True
                self._load_logo()
            self.no_white.set_active(self.logo.no_white)
            self._update()

    def _choose_output(self):
        paths = self._ask(_("Where should the copies go?"), self.Gtk.FileChooserAction.SELECT_FOLDER, _("_Use This Folder"))
        if paths:
            self.output = paths[0]
            self._update()

    def _dropped(self, _widget, _context, _x, _y, data, _info, _time):
        paths = [Gio.File.new_for_uri(uri).get_path() for uri in data.get_uris()]
        self._add([path for path in paths if path])

    def _add(self, paths):
        if self.working or not paths:
            return
        new = [path for path in get_photos(paths) if path not in self.photos and path != self.logo.path]
        if not new:
            self.note.set_text(_("There are no more photos in there."))
            return
        first = len(self.photos)
        self.photos += new
        self.note.set_text('')
        self.open.hide()
        self._show(first)

    def _load_logo(self):
        self.logo.pixbuf = None
        if self.logo.path:
            try:
                self.logo.load()
            except GLib.Error as error:
                self.note_later = error.message
        opaque = self.logo.is_opaque() or self.logo.no_white
        self.no_white.set_no_show_all(not opaque)
        self.no_white.set_visible(opaque)
        if self.logo.pixbuf:
            w, h = self.logo.pixbuf.get_width(), self.logo.pixbuf.get_height()
            scale = min(200 / w, 64 / h)
            self.logo_image.set_from_pixbuf(self.logo.pixbuf.scale_simple(
                max(1, int(w * scale)), max(1, int(h * scale)), self.GdkPixbuf.InterpType.BILINEAR))
            self.logo_button.set_label(os.path.basename(self.logo.path))
        else:
            self.logo_image.clear()
            self.logo_button.set_label(_("Choose Your Logo..."))
        self.logo_button.set_image(self.logo_image)

    # ---- Its place -----------------------------------------------------------

    def _no_white_toggled(self, button):
        if button.get_active() != self.logo.no_white:
            self.logo.no_white = button.get_active()
            self._load_logo()
            self._update()

    def _pattern_toggled(self, button):
        self.logo.pattern = button.get_active()
        # so many of them hide the photo
        if self.logo.pattern and self.logo.opacity > 0.4:
            self.opacity.set_value(25)
        elif not self.logo.pattern and self.logo.opacity < 0.4:
            self.opacity.set_value(80)
        self._update()

    def _place_toggled(self, button, i):
        if not self.updating:
            self.logo.x, self.logo.y = (i % 3) / 2, (i // 3) / 2
            self._update()

    def _get_frame(self):
        """Where the photo is in the window: x, y, width, height"""
        width, height = self.area.get_allocated_width(), self.area.get_allocated_height()
        scale = min(width / self.photo.get_width(), height / self.photo.get_height())
        w, h = self.photo.get_width() * scale, self.photo.get_height() * scale
        return (width - w) / 2, (height - h) / 2, w, h

    def _pressed(self, _area, event):
        if self.photo is None:
            self._choose_photos()
        elif self.logo.pixbuf is None:
            self._choose_logo()
        else:
            left, top, width, height = self._get_frame()
            x, y, w, h = self.logo.get_place(width, height)
            inside = 0 <= event.x - left - x <= w and 0 <= event.y - top - y <= h
            self.grip = (event.x - left - x, event.y - top - y) if inside else (w / 2, h / 2)
            self._dragged(_area, event)
        return True

    def _dragged(self, _area, event):
        if self.photo is None or self.logo.pixbuf is None or self.logo.pattern or self.working or not self.grip:
            return True
        left, top, width, height = self._get_frame()
        _x, _y, w, h = self.logo.get_place(width, height)
        margin = min(0.04 * min(width, height), (width - w) / 2, (height - h) / 2)
        room = max(1e-6, width - w - 2 * margin), max(1e-6, height - h - 2 * margin)
        place = [clamp((event.x - left - self.grip[0] - margin) / room[0], 0.0, 1.0),
                 clamp((event.y - top - self.grip[1] - margin) / room[1], 0.0, 1.0)]
        # it stays in the middle for a moment
        self.logo.x, self.logo.y = (0.5 if abs(value - 0.5) < 0.025 else value for value in place)
        self._update()
        return True

    # ---- What is seen --------------------------------------------------------

    updating = False
    grip = None

    def _show(self, i):
        self.shown = clamp(i, 0, len(self.photos) - 1)
        self.photo = None
        path = self.photos[self.shown]
        try:
            photo = self.GdkPixbuf.Pixbuf.new_from_file_at_size(path, 1100, 1100)
            self.photo = photo.apply_embedded_orientation()
        except GLib.Error:
            image = Gimp.file_load(Gimp.RunMode.NONINTERACTIVE, Gio.File.new_for_path(path))
            if image is not None:
                image.policy_rotate(False)
                self.photo = image.get_thumbnail(1000, 1000, Gimp.PixbufTransparency.SMALL_CHECKS)
                image.delete()
        if self.photo is None:
            self.photos.pop(self.shown)
            self.note.set_text(_("%s could not be opened and was left out.") % os.path.basename(path))
            if self.photos:
                self._show(self.shown)
                return
        self._update()

    def _get_output(self):
        return self.output or (os.path.join(os.path.dirname(self.photos[0]), _("With logo")) if self.photos else None)

    def _update(self):
        n = len(self.photos)
        self.updating = True
        for i, button in enumerate(self.places):
            button.set_active(not self.logo.pattern and self.logo.x == (i % 3) / 2 and self.logo.y == (i // 3) / 2)
            button.set_sensitive(not self.logo.pattern)
        self.updating = False
        ready = self.logo.pixbuf is not None
        self.count.set_text(_("None yet. You can also drop them here.") if not n
                            else _("One photo") if n == 1 else _("%d photos") % n)
        self.number.set_text('%d / %d' % (self.shown + 1, n) if n else '')
        self.steps.set_opacity(1.0 if n > 1 else 0.0)
        self.steps.set_sensitive(n > 1)
        self.settings.set_sensitive(ready)
        output = self._get_output()
        self.folder.set_visible(bool(output))
        self.folder.set_no_show_all(not output)
        self.folder.set_label(_("Copies go to: %s") % os.path.basename(output) if output else '')
        self.go.set_label(_("Stop") if self.working
                          else _("Choose photos first") if not n
                          else _("Now choose your logo") if not ready
                          else _("Put it on this photo") if n == 1 else _("Put it on all %d photos") % n)
        self.go.set_sensitive(self.working or bool(n and ready))
        self.side.set_sensitive(not self.working)
        self.folder.set_sensitive(not self.working)
        self.area.queue_draw()

    def _draw(self, area, cr):
        width, height = area.get_allocated_width(), area.get_allocated_height()
        if self.photo is None:
            color = area.get_style_context().get_color(self.Gtk.StateFlags.NORMAL)
            color.alpha = 0.6
            self.Gdk.cairo_set_source_rgba(cr, color)
            cr.set_line_width(2)
            cr.set_dash([8, 6])
            cr.rectangle(2, 2, width - 4, height - 4)
            cr.stroke()
            layout = area.create_pango_layout(_("Drop your photos here, or click to choose them"))
            w, h = layout.get_pixel_size()
            cr.move_to((width - w) / 2, (height - h) / 2)
            from gi.repository import PangoCairo
            PangoCairo.show_layout(cr, layout)
            return True
        x, y, w, h = self._get_frame()
        cr.translate(x, y)
        cr.rectangle(0, 0, w, h)
        cr.clip()
        cr.save()
        cr.scale(w / self.photo.get_width(), h / self.photo.get_height())
        self.Gdk.cairo_set_source_pixbuf(cr, self.photo, 0, 0)
        cr.paint()
        cr.restore()
        if self.logo.pixbuf:
            self.logo.draw(cr, w, h)
        return True

    # ---- The work ------------------------------------------------------------

    def _start(self):
        if self.working:
            self.stopped = True
            return
        output = self._get_output()
        try:
            os.makedirs(output, exist_ok=True)
        except OSError as error:
            self.note.set_text(str(error))
            return
        self._write()
        self.working, self.stopped = True, False
        self.last_output = output
        self.open.hide()
        self.bar.show()
        self._update()
        settings = {'edit': 'none', 'table': None, 'size': 0, 'text': '', 'format': 'same', 'quality': 95, 'logo': self.logo}
        self._work(iter(enumerate(list(self.photos))), len(self.photos), output, settings, [], 0)

    def _work(self, rest, n, output, settings, errors, done):
        """One photo, then the window is drawn, then the next one"""
        i, path = next(rest, (n, None))
        self.bar.set_fraction(min(1.0, i / n))
        self.bar.set_text('%d %%' % (100 * i // n))
        if path is None or self.stopped:
            self._finished(n, done, errors)
            return
        self.note.set_text(_("Photo {number} of {all}: {name}").format(number=i + 1, all=n, name=os.path.basename(path)))

        def work():
            try:
                process_one(path, output, settings)
                good = 1
            except Exception as error:
                errors.append('%s: %s' % (os.path.basename(path), error))
                good = 0
            self._work(rest, n, output, settings, errors, done + good)
            return False
        GLib.timeout_add(30, work)

    def _finished(self, n, done, errors):
        self.working = False
        self.bar.hide()
        text = (_("Stopped. {done} of {all} photos are ready.") if self.stopped
                else _("Done! {done} of {all} photos are ready.")).format(done=done, all=n)
        self.note.set_text('\n'.join([text] + errors[:5]))
        self.open.set_visible(done > 0)
        self._update()

    def _open_folder(self):
        context = Gio.AppLaunchContext()
        for variable in ('LD_PRELOAD', 'GIO_MODULE_DIR', 'GTK_PATH', 'GTK_IM_MODULE_FILE', 'GI_TYPELIB_PATH',
                         'GDK_PIXBUF_MODULEDIR', 'GDK_PIXBUF_MODULE_FILE') if os.environ.get('APPDIR') else ():
            context.unsetenv(variable)
        try:
            Gio.AppInfo.launch_default_for_uri(Gio.File.new_for_path(self.last_output).get_uri(), context)
        except GLib.Error:
            self.note.set_text(self.last_output)

    def _close(self, *_args):
        if self.working:
            self.stopped = True
            return True
        self._write()
        self.Gtk.main_quit()
        return False


def run_logo(procedure, config, data):
    if config.get_property('run-mode') == Gimp.RunMode.INTERACTIVE:
        window = LogoWindow()
        window.Gtk.main()
        return procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())

    source, logo = config.get_property('source'), config.get_property('logo')
    output = config.get_property('output')
    if not source or not logo:
        return fail(procedure, _("Choose the folder with your photos."))
    photos = get_photos([source.get_path()])
    output = output.get_path() if output else os.path.join(source.get_path(), _("With logo"))
    place = PLACES.index(config.get_property('place'))
    errors = []
    try:
        logo = Logo(logo.get_path(), (place % 3) / 2, (place // 3) / 2, config.get_property('size') / 100,
                    config.get_property('opacity') / 100, config.get_property('pattern'))
        logo.load()
        os.makedirs(output, exist_ok=True)
    except (GLib.Error, OSError) as error:
        return fail(procedure, str(error))
    for path in photos:
        try:
            process_one(path, output, {'edit': 'none', 'table': None, 'size': 0, 'text': '', 'format': 'same',
                                       'quality': 95, 'logo': logo})
        except Exception as error:
            errors.append('%s: %s' % (os.path.basename(path), error))
    if errors or not photos:
        return fail(procedure, '\n'.join(errors) or _("There are no photos in this folder."))
    return procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())


class ProcessPhotos(Gimp.PlugIn):
    def do_set_i18n(self, procname):
        return True, 'gimp30-python', None

    def do_query_procedures(self):
        return [PROC_NAME, LOGO_PROC]

    def _create_logo_procedure(self, name):
        procedure = Gimp.Procedure.new(self, name, Gimp.PDBProcType.PLUGIN, run_logo, None)
        procedure.set_documentation(
            _("Put your logo on many photos at once"),
            _("Shows your logo in a photo, where you can drag it to its place, "
              "and puts it on all the others in the same way. The originals "
              "stay as they are."),
            name)
        procedure.set_menu_label(_("My _Logo on Many Photos..."))
        procedure.set_attribution("GIMPCraft", "GIMPCraft", "2026")
        procedure.add_menu_path('<Image>/File/[Export]')

        flags = GObject.ParamFlags.READWRITE
        folder = Gimp.FileChooserAction.SELECT_FOLDER
        procedure.add_enum_argument("run-mode", _("Run mode"), _("The run mode"),
                                    Gimp.RunMode, Gimp.RunMode.INTERACTIVE, flags)
        procedure.add_file_argument("source", _("_Photos in"), _("The folder with the photos"), folder, True, None, flags)
        procedure.add_file_argument("output", _("Save _copies in"), _("The folder for the copies"), folder, True, None, flags)
        procedure.add_file_argument("logo", _("_Logo"), _("A picture, best a transparent PNG"),
                                    Gimp.FileChooserAction.OPEN, True, None, flags)
        places = Gimp.Choice.new()
        for i, place in enumerate(PLACES):
            places.add(place, i, place, "")
        procedure.add_choice_argument("place", _("Pl_ace"), _("Where it is"), places, 'bottom-right', flags)
        procedure.add_double_argument("size", _("_Size"), _("Compared to the shorter side of the photo"),
                                      1.0, 100.0, 22.0, flags)
        procedure.add_double_argument("opacity", _("_Opacity"), _("How strong it is"), 1.0, 100.0, 80.0, flags)
        procedure.add_boolean_argument("pattern", _("All _over"), _("Many of them, all over the photo"), False, flags)
        return procedure

    def do_create_procedure(self, name):
        if name == LOGO_PROC:
            return self._create_logo_procedure(name)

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
