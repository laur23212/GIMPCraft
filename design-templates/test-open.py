# Opens every template with an installed GIMPCraft, with its pictures. For the tests of the finished downloads.
#
#   gimp-console-3.3 -i --batch-interpreter python-fu-eval --batch "exec(open('.../test-open.py').read())" --quit
"""exports: the line "TEMPLATES OK <number>" or "TEMPLATES BAD <what>", also in the file $TEMPLATES_RESULT
used_by: .github/workflows/linux-flatpak.yml, build/windows/installer/4_test-updater.ps1
rules:   the templates are those of $TEMPLATES_FOLDER, else the installed ones. A release has only previews, and it
         must know every template: one which is not in its catalogue.json can't be downloaded
agent:   claude-opus-5-6 | anthropic | 2026-12-31 | smaller templates | created
"""

import glob
import json
import os

from gi.repository import Gimp, Gio

INSTALLED = os.path.join(Gimp.data_directory(), 'design-templates')
FOLDER = os.environ.get('TEMPLATES_FOLDER') or INSTALLED


def _load(path):
    return Gimp.file_load(Gimp.RunMode.NONINTERACTIVE, Gio.File.new_for_path(path))


def _every(layers):
    for layer in layers:
        yield layer
        if layer.is_group():
            yield from _every(layer.get_children())


def _check():
    paths = sorted(glob.glob(os.path.join(FOLDER, '*', '*.xcf.xz')))
    used, bad = set(), []
    with open(os.path.join(INSTALLED, 'catalogue.json'), encoding='utf-8') as file:
        known = json.load(file)['files']
    for path in paths:
        name = os.path.relpath(path, FOLDER)
        if name.replace(os.sep, '/') not in known:
            bad.append(name + ': not in catalogue.json')
        try:
            image = _load(path)
            if not os.path.isfile(os.path.join(INSTALLED, name[:-len('.xcf.xz')] + '.png')):
                bad.append(name + ': no preview')
            for layer in _every(image.get_layers()):
                note = layer.get_parasite('gimpcraft-picture')
                if not note:
                    continue
                file = bytes(note.get_data()).rstrip(b'\0').decode()
                picture = _load(os.path.join(FOLDER, 'pictures', file))
                if (picture.get_width(), picture.get_height()) != (layer.get_width(), layer.get_height()):
                    bad.append('%s: %s has another size' % (name, file))
                used.add(file)
                picture.delete()
            image.delete()
        except Exception as error:
            bad.append('%s: %s' % (name, error))
    extra = {name for name in os.listdir(os.path.join(FOLDER, 'pictures')) if not name.endswith('.md')} - used
    if extra:
        bad.append('nobody uses %s' % ', '.join(sorted(extra)))
    if len(paths) < 200:
        bad.append('only %d templates' % len(paths))
    return 'TEMPLATES BAD ' + '; '.join(bad) if bad else 'TEMPLATES OK %d' % len(paths)


_result = _check()
print(_result)
if os.environ.get('TEMPLATES_RESULT'):
    with open(os.environ['TEMPLATES_RESULT'], 'w') as _file:
        _file.write(_result + '\n')
