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

"""The file that somebody sends to the makers of GIMPCraft, so that a template can become one of those for everybody.

exports: ENDING, clean_name, write, read, note_path, read_note, write_note
used_by: ready_designs.py, save_template.py, design-templates/add-template.py, test-template-package.py
rules:   only the standard library, add-template.py runs it without GIMP. It is a ZIP, because GitHub takes these:
         template.xcf, preview.png and template.json. What read() gives was made by a stranger: names are checked,
         nothing in it is ever a path, and its size is limited
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | photo to template | created
"""

import json
import os
import re
import zipfile

ENDING = '.gimpcraft.zip'
PARTS = {'template.xcf': 200e6, 'preview.png': 20e6, 'template.json': 1e6}
VERSION = 1


def clean_name(name):
    """One that every computer can use for a file"""
    name = re.sub(r'[\x00-\x1f<>:"/\\|?*]', ' ', name)
    return re.sub(r'\s+', ' ', name).strip(' .')[:80] or 'Template'


def write(path, xcf, preview, about):
    """xcf, preview: files. about: a dictionary with name, category, width, height, texts and fonts"""
    part = path + '.part'
    try:
        with zipfile.ZipFile(part, 'w', zipfile.ZIP_DEFLATED) as file:
            file.write(xcf, 'template.xcf')
            file.write(preview, 'preview.png')
            file.writestr('template.json', json.dumps(dict(about, gimpcraft_template=VERSION), ensure_ascii=False, indent=1))
        os.replace(part, path)
    finally:
        if os.path.exists(part):
            os.remove(part)


def read(path):
    """(about, xcf, preview) as bytes. ValueError if it is something else"""
    try:
        with zipfile.ZipFile(path) as file:
            sizes = {info.filename: info.file_size for info in file.infolist()}
            if set(sizes) != set(PARTS) or any(sizes[name] > most for name, most in PARTS.items()):
                raise ValueError('not a template of GIMPCraft')
            about = json.loads(file.read('template.json').decode())
            xcf, preview = file.read('template.xcf'), file.read('preview.png')
    except (zipfile.BadZipFile, UnicodeDecodeError, json.JSONDecodeError, RuntimeError, NotImplementedError) as error:
        raise ValueError('not a template of GIMPCraft: %s' % error) from error
    if not isinstance(about, dict) or about.get('gimpcraft_template') != VERSION:
        raise ValueError('made by another version of GIMPCraft')
    if not xcf.startswith(b'gimp xcf ') or not preview.startswith(b'\x89PNG'):
        raise ValueError('its files are damaged')
    about['name'] = clean_name(str(about.get('name', '')))
    about['category'] = re.sub(r'[^a-z]', '', str(about.get('category', '')))
    return about, xcf, preview


# ---- Next to an own template: where it belongs ---------------------------------

def note_path(path):
    return path + '.json'


def read_note(path):
    """{'category': ...} of an own template, or nothing"""
    try:
        with open(note_path(path), encoding='utf-8') as file:
            note = json.load(file)
    except (OSError, ValueError):
        return {}
    return {key: value for key, value in note.items() if isinstance(value, str)} if isinstance(note, dict) else {}


def write_note(path, category):
    with open(note_path(path), 'w', encoding='utf-8') as file:
        json.dump({'category': category}, file)
