# Run this after the others: it moves the larger pictures of the templates out of the XCF files, into "pictures".
# There they are WebP files, a quarter of the size. The app puts them back when a template is opened.
#
#   MAKE_SMALL=$PWD/make-small.py gimp-console-3.3 -i --batch-interpreter python-fu-eval \
#     -b "import os; exec(open(os.environ['MAKE_SMALL']).read())" --quit
#   pngquant --force --ext .png --speed 1 --quality 70-98 */*.png
"""exports: *.xcf.xz, pictures/*-a.webp, -b.webp...
used_by: nobody, the results are committed
rules:   ONLY=name,name does only these. It can run again, what is out already stays there. Text and frames are not touched.
agent:   claude-opus-5-6 | anthropic | 2026-12-31 | smaller templates | created
"""

import glob
import lzma
import os
import tempfile

from gi.repository import Gimp, Gio

HERE = os.path.dirname(os.environ['MAKE_SMALL'])
PICTURE = 'gimpcraft-picture'
WORTH = 30000           # bytes, below that a file of its own only costs time
TEMP = tempfile.mkdtemp()


def every(layers):
    for layer in layers:
        yield layer
        if layer.is_group():
            yield from every(layer.get_children())


def write_xcf(image, path):
    raw = os.path.join(TEMP, 'x.xcf')
    Gimp.file_save(Gimp.RunMode.NONINTERACTIVE, image, Gio.File.new_for_path(raw), None)
    with open(raw, 'rb') as file, open(path, 'wb') as small:
        small.write(lzma.compress(file.read(), preset=9 | lzma.PRESET_EXTREME))
    return os.path.getsize(path)


def write_webp(image, path):
    procedure = Gimp.get_pdb().lookup_procedure('file-webp-export')
    config = procedure.create_config()
    for key, value in (('run-mode', Gimp.RunMode.NONINTERACTIVE), ('image', image), ('file', Gio.File.new_for_path(path)), ('quality', 91.0),
                       ('alpha-quality', 100.0), ('use-sharp-yuv', True), ('include-exif', False), ('include-xmp', False), ('include-iptc', False),
                       ('include-thumbnail', False), ('include-color-profile', False)):
        config.set_property(key, value)
    procedure.run(config)
    return os.path.getsize(path)


def smaller(path):
    name = os.path.basename(path)[:-len('.xcf.xz')]
    image = Gimp.file_load(Gimp.RunMode.NONINTERACTIVE, Gio.File.new_for_path(path))
    image.undo_disable()
    letters = iter('abcdefghijklmnopqrstuvwxyz')
    taken = 0
    for layer in every(image.get_layers()):
        if layer.is_group() or layer.is_text_layer() or layer.get_parasite(PICTURE):
            continue
        single = Gimp.Image.new(layer.get_width(), layer.get_height(), Gimp.ImageBaseType.RGB)
        single.undo_disable()
        twin = Gimp.Layer.new_from_drawable(layer, single)
        for effect in twin.get_filters():
            effect.delete()
        twin.set_lock_position(False)
        single.insert_layer(twin, None, 0)
        twin.set_offsets(0, 0)
        twin.set_visible(True)
        twin.set_opacity(100)
        twin.set_mode(Gimp.LayerMode.NORMAL)
        if twin.get_mask():
            twin.remove_mask(Gimp.MaskApplyMode.DISCARD)
        inside = write_xcf(single, os.path.join(TEMP, 'x.xz'))
        if inside > WORTH:
            outside = os.path.join(TEMP, 'x.webp')
            if write_webp(single, outside) < .65 * inside:
                file = '%s-%s.webp' % (name, next(letters))
                with open(outside, 'rb') as source, open(os.path.join(HERE, 'pictures', file), 'wb') as target:
                    target.write(source.read())
                layer.fill(Gimp.FillType.TRANSPARENT if layer.has_alpha() else Gimp.FillType.WHITE)
                layer.attach_parasite(Gimp.Parasite.new(PICTURE, Gimp.PARASITE_PERSISTENT, file.encode() + b'\0'))
                taken += 1
        single.delete()
    if taken:
        write_xcf(image, path)
    image.delete()
    return taken


for _path in sorted(glob.glob(os.path.join(HERE, '*', '*.xcf.xz'))):
    if os.environ.get('ONLY') and os.path.basename(_path)[:-len('.xcf.xz')] not in os.environ['ONLY'].split(','):
        continue
    print('small', os.path.relpath(_path, HERE), smaller(_path))
