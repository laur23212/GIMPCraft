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

"""Designs for AI assistants that are connected through MCP, and what "Create with AI" shares with them.

exports: PROC_NAME, folder, cache, save_brief, read_brief, finish_brief, open_design, create_procedure
used_by: local-ai.py, create_ai.py, ../gimp-agent-bridge/gimp_agent_mcp/server.py (through the PDB)
rules:   one text goes in and one comes out, both JSON, so that the MCP server needs no GIMP types.
         An assistant uses the same layouts and picture sources as the window.
agent:   claude-opus-5-6 | anthropic | 2026-12-27 | created
"""

import json
import os
import time

import gi
gi.require_version('Gimp', '3.0')
gi.require_version('GdkPixbuf', '2.0')
from gi.repository import GdkPixbuf, Gimp, GLib, GObject

import design_ai
import design_builder
import design_layouts as dl
import photo_sources

def _(message): return GLib.dgettext(None, message)

PROC_NAME = 'python-fu-create-with-ai-design'
SHEET_COLUMNS, SHEET_CELL = 4, 240


def folder():
    return os.path.join(Gimp.directory(), 'local-ai', 'create')


def cache():
    return os.path.join(folder(), 'pictures')


def picture_keys():
    """The person's own keys for the picture websites"""
    return photo_sources.read_keys(folder())


# ---- What the person asked for ----------------------------------------------

def _write(name, value):
    os.makedirs(folder(), exist_ok=True)
    path = os.path.join(folder(), name)
    with open(path + '.new', 'w', encoding='utf-8') as file:
        json.dump(value, file, ensure_ascii=False, indent=1)
    os.replace(path + '.new', path)


def _read(name):
    try:
        with open(os.path.join(folder(), name), encoding='utf-8') as file:
            value = json.load(file)
        return value if isinstance(value, dict) else {}
    except (OSError, ValueError):
        return {}


def save_brief(brief):
    """The state is waiting, then working when an assistant has read it, then done"""
    _write('brief.json', dict(brief, state='waiting', created=time.time()))


def read_brief():
    return _read('brief.json')


def finish_brief(state):
    brief = read_brief()
    if brief:
        _write('brief.json', dict(brief, state=state))


# ---- What an assistant can do -----------------------------------------------

def _get_brief(_request):
    brief = read_brief()
    waiting = brief.get('state') in ('waiting', 'working')
    if waiting:
        finish_brief('working')
    return {
        'request': {key: brief.get(key) for key in ('text', 'format', 'layout', 'occasion', 'pictures', 'references')}
                   if waiting else None,
        'formats': {entry[0]: '%s, %d x %d pixels' % (entry[1], entry[2], entry[3]) for entry in dl.FORMATS},
        'choices': design_ai.rules(),
        'words': {name: title for name, title, _hint in dl.FIELDS},
        'picture_kinds': list(photo_sources.KINDS)}


def _find_pictures(request):
    found = photo_sources.search(str(request.get('query') or ''), request.get('kind'),
                                 max(1, min(24, int(request.get('count') or 12))), cache(), picture_keys())
    known = _read('found.json')
    known.update({picture['id']: picture for picture in found})
    _write('found.json', dict(list(known.items())[-300:]))
    return {'pictures': [{'id': picture['id'], 'title': picture['title'], 'by': photo_sources.credit(picture),
                          'shape': picture.shape} for picture in found],
            'sheet': _sheet(found) if found else None}


def _sheet(pictures):
    """A PNG file with all of them, in reading order, for an assistant that can see"""
    rows = -(-len(pictures) // SHEET_COLUMNS)
    sheet = GdkPixbuf.Pixbuf.new(GdkPixbuf.Colorspace.RGB, False, 8, SHEET_COLUMNS * SHEET_CELL, rows * SHEET_CELL)
    sheet.fill(0xffffffff)
    for number, picture in enumerate(pictures):
        try:
            small = GdkPixbuf.Pixbuf.new_from_file_at_size(photo_sources.fetch(picture, cache()),
                                                           SHEET_CELL - 12, SHEET_CELL - 12)
        except (photo_sources.SourceError, GLib.Error):
            continue
        width, height = small.get_width(), small.get_height()
        x = number % SHEET_COLUMNS * SHEET_CELL + (SHEET_CELL - width) // 2
        y = number // SHEET_COLUMNS * SHEET_CELL + (SHEET_CELL - height) // 2
        small.composite(sheet, x, y, width, height, x, y, 1, 1, GdkPixbuf.InterpType.NEAREST, 255)
    path = os.path.join(cache(), 'sheet.png')
    sheet.savev(path, 'png', [], [])
    return path


def _create(request):
    known, files, credits = _read('found.json'), [], []
    for name in request.get('pictures') or []:
        if name in known:
            picture = photo_sources.Picture(known[name])
            files.append(photo_sources.fetch(picture, cache(), 'url'))
            credits.append(photo_sources.credit(picture))
        elif os.path.isfile(str(name)):
            files.append(design_builder.readable_file(str(name), cache()))
        else:
            raise ValueError('There is no picture %s. Use an id from the picture search, or the path of a file.' % name)
    for key, table in (('format', dl.FORMATS), ('layout', dl.LAYOUTS), ('palette', dl.PALETTES),
                       ('lettering', dl.LETTERINGS)):
        if request.get(key) not in [entry[0] for entry in table]:
            raise ValueError('%s must be one of: %s' % (key, ', '.join(entry[0] for entry in table)))
    given = request.get('words') or {}
    words = {name: str(given.get(name) or '') for name, _title, _hint in dl.FIELDS}
    image = open_design(dict(request, words=dict(words, credit=', '.join(dict.fromkeys(credits))), files=files))
    finish_brief('done')
    shown = ' '.join(layer.get_text() or '' for layer in image.get_layers() if layer.is_text_layer())
    missing = [name for name, text in words.items()
               if ' '.join(text.split()).lower() not in ' '.join(shown.split()).lower()]
    return {'image_id': image.get_id(), 'width': image.get_width(), 'height': image.get_height(),
            'too_long': missing, 'layers': [layer.get_name() for layer in image.get_layers()]}


def open_design(design):
    """Builds it in full size and shows it"""
    image = design_builder.build(design)
    title = max((layer for layer in image.get_layers() if layer.is_text_layer()),
                key=lambda layer: layer.get_font_size()[0], default=None)
    if title:
        image.set_selected_layers([title])      # the first thing people want to change
    try:
        Gimp.Display.new(image)
        Gimp.displays_flush()
    except TypeError:
        pass                                # gimp-console has no displays
    return image


_ACTIONS = {'brief': _get_brief, 'pictures': _find_pictures, 'create': _create}


def _run(procedure, config, _data):
    try:
        action = _ACTIONS.get(config.get_property('action'))
        if not action:
            raise ValueError('action must be one of: %s' % ', '.join(_ACTIONS))
        request = json.loads(config.get_property('request') or '{}')
        if not isinstance(request, dict):
            raise ValueError('request must be a JSON object')
        reply = action(request)
    except (ValueError, TypeError, OSError, GLib.Error, photo_sources.SourceError) as error:
        # For the assistant, which tries again. As an error it would be a message on the person's screen.
        reply = {'error': str(error)}
    values = procedure.new_return_values(Gimp.PDBStatusType.SUCCESS, GLib.Error())
    values.remove(1)
    values.insert(1, GObject.Value(GObject.TYPE_STRING, json.dumps(reply, ensure_ascii=False)))
    return values


def create_procedure(plug_in):
    procedure = Gimp.Procedure.new(plug_in, PROC_NAME, Gimp.PDBProcType.PLUGIN, _run, None)
    procedure.set_documentation(_("Make a poster or a card from a layout, words and pictures"),
                                _("For AI assistants that are connected through MCP."), PROC_NAME)
    procedure.set_attribution('GIMPCraft', 'GIMPCraft', '2026')
    flags = GObject.ParamFlags.READWRITE
    procedure.add_string_argument('action', _("_Action"), ', '.join(_ACTIONS), 'brief', flags)
    procedure.add_string_argument('request', _("_Request"), _("JSON"), '{}', flags)
    procedure.add_string_return_value('reply', _("Reply"), _("JSON"), '', flags)
    return procedure
