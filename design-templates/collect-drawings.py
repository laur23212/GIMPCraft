# Takes the drawings out of the templates, each as a PNG without the empty space around it.
"""exports: nothing. It runs in GIMP: SRC=design-templates OUTL=FOLDER PART=0/1 gimp -i --batch-interpreter python-fu-eval -b "exec(open('collect-drawings.py').read())" --quit
used_by: whoever adds elements from the templates. make-elements.py reads the folder
rules:   texts and photos are left out. PART=2/8 is the third of eight processes
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | elements | created
"""

import glob
import lzma
import os
import re

import gi
gi.require_version('Gimp', '3.0')
from gi.repository import Gimp, Gio

SOURCE, FOLDER = os.environ['SRC'], os.environ['OUTL']
PART, PARTS = map(int, os.environ.get('PART', '0/1').split('/'))
LARGEST, SMALLEST = 1100, 24


def drawings(image):
    """(number, layer) of those with pixels of their own"""
    todo, number = list(image.get_layers()), 0
    while todo:
        layer = todo.pop(0)
        if layer.is_group():
            todo = list(layer.get_children()) + todo
            continue
        number += 1
        if not layer.is_text_layer() and layer.has_alpha() and not layer.get_parasite('gimpcraft-picture'):
            yield number, layer


def keep(layer, path):
    w, h = layer.get_width(), layer.get_height()
    image = Gimp.Image.new(w, h, Gimp.ImageBaseType.RGB)
    image.undo_disable()
    twin = Gimp.Layer.new_from_drawable(layer, image)
    twin.set_lock_position(False)
    image.insert_layer(twin, None, 0)
    twin.set_offsets(0, 0)
    twin.set_visible(True)
    for effect in twin.get_filters():
        effect.delete()
    image.select_item(Gimp.ChannelOps.REPLACE, twin)
    _, some, x1, y1, x2, y2 = Gimp.Selection.bounds(image)
    Gimp.Selection.none(image)
    w, h = x2 - x1, y2 - y1
    if some and min(w, h) >= SMALLEST:
        image.crop(w, h, x1, y1)
        scale = min(1, LARGEST / max(w, h))
        if scale < 1:
            image.scale(max(1, round(w * scale)), max(1, round(h * scale)))
        Gimp.file_save(Gimp.RunMode.NONINTERACTIVE, image, Gio.File.new_for_path(path), None)
    image.delete()


os.makedirs(FOLDER, exist_ok=True)
for path in sorted(glob.glob(os.path.join(SOURCE, '*', '*.xcf.xz')))[PART::PARTS]:
    unpacked = os.path.join(FOLDER, '_%d.xcf' % PART)
    with open(unpacked, 'wb') as file:
        file.write(lzma.open(path).read())
    opened = Gimp.file_load(Gimp.RunMode.NONINTERACTIVE, Gio.File.new_for_path(unpacked))
    opened.undo_disable()
    for count, drawing in drawings(opened):
        name = re.sub('[^a-z0-9]+', '-', drawing.get_name().lower()).strip('-')
        keep(drawing, os.path.join(FOLDER, '%s~%02d~%s.png' % (os.path.basename(path)[:-7], count, name)))
    opened.delete()
    os.unlink(unpacked)
