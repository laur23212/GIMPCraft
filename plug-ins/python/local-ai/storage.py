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

"""What GIMPCraft keeps on this computer, and how much room that takes. After the Storage page of Dafin.

exports: Places, Item, look(), remove()
used_by: storage_window.py
related: local_downloads.py, app/dialogs/select-subject.c and remove-object.c download the AI models
rules:   every file is counted once, and what is in no other item is in "settings", so the sum is right.
         remove() only deletes what can be downloaded or made again: never settings, own templates or unknown files.
         Nothing of the GIMP library is used here, the tests run without it.
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | storage | created
"""

import collections
import os
import shutil

import local_downloads
import template_store

def N_(message): return message

OWN_TEMPLATES = 'design-templates'      # below the folder of the settings

# gimp: the folder of the settings. data, cache: those of the user, where GIMPCraft has one of its own
Places = collections.namedtuple('Places', 'gimp data cache')
# paths: all its files and folders. removable: remove() can be called
Item = collections.namedtuple('Item', 'id kind name detail bytes folder paths removable')

KINDS = (('templates', N_("Templates"), '#7c3aed'), ('ai', N_("AI models"), '#f59e0b'), ('cache', N_("Cache"), '#10b981'),
         ('program', N_("The program"), '#3b82f6'), ('settings', N_("Settings and your own things"), '#94a3b8'))

# The beginnings of the names of what the C part downloads
MODELS = (('select-subject', ('ben2',), N_("Select Subject"), N_("Selects the person or thing in a photo with one click, also hair")),
          ('remove', ('inpainting-lama',), N_("Remove from Photo"), N_("Removes people and things, and continues what was behind them")),
          ('remove-ai', ('sd15-', 'lcm-lora'), N_("Remove from Photo with AI"),
           N_("The same for difficult places, an AI draws what could be there")))


def _count(paths, seen):
    """Bytes. seen: the files that were counted before; a file can have two names"""
    total = 0
    for path in paths:
        for root, _folders, names in os.walk(path) if os.path.isdir(path) else [(os.path.dirname(path), (), [os.path.basename(path)])]:
            for name in names:
                try:
                    about = os.lstat(os.path.join(root, name))
                except OSError:
                    continue
                known = about.st_dev, about.st_ino or os.path.join(root, name)
                if known not in seen:
                    seen.add(known)
                    total += about.st_size
    return total


def look(places, program):
    """A list of Item. program: the file or folder of GIMPCraft itself, or None"""
    data, ai = os.path.join(places.data, 'GIMPCraft'), os.path.join(places.gimp, 'local-ai')
    models, seen, found = os.path.join(data, 'models'), set(), []

    def add(id_, kind, name, detail, folder, paths, removable=True):
        paths = [path for path in paths if os.path.lexists(path)]
        size = _count(paths, seen)
        if size:
            found.append(Item(id_, kind, name, detail, size, folder, paths, removable))

    templates = template_store.user_folder(places.data)
    own = os.path.join(places.gimp, OWN_TEMPLATES)
    add('templates', 'templates', N_("Templates"), N_("Choose which ones to keep"), templates, [templates], False)
    add('own', 'templates', N_("My templates"), N_("Those you made or added. They can not be downloaded again"), own, [own], False)
    names = sorted(os.listdir(models)) if os.path.isdir(models) else []
    for id_, starts, name, detail in MODELS:
        add(id_, 'ai', name, detail, models, [os.path.join(models, file) for file in names if file.startswith(starts)])
    for id_, name, detail in (('fill', N_("AI Fill and AI Reimagine"), N_("Draws what you describe, or a layer in another style")),
                              ('chat', N_("Local AI assistant"), N_("Edits the picture when you ask for it in a chat"))):
        add(id_, 'ai', name, detail, os.path.join(ai, 'models'), local_downloads.own_paths(ai, id_))
    cache = os.path.join(places.cache, 'GIMPCraft')
    add('cache', 'cache', N_("Cache"), N_("Small copies of pictures. They are made again when they are needed"), cache, [cache])
    updates = os.path.join(data, 'updates')
    add('updates', 'cache', N_("Updates"), N_("Left from the last update"), updates, [updates], False)
    if program:
        add('program', 'program', 'GIMPCraft', N_("The program itself"), os.path.dirname(program), [program], False)
    add('settings', 'settings', N_("Settings and your own things"), N_("Brushes, settings, downloaded pictures"), places.gimp,
        [places.gimp, data], False)
    return found


def remove(places, item):
    if not item.removable:
        raise ValueError(item.id)
    if item.id in local_downloads.FEATURES:
        local_downloads.remove(os.path.join(places.gimp, 'local-ai'), item.id)
        return
    for path in item.paths:
        if os.path.isdir(path):
            shutil.rmtree(path)
        else:
            os.remove(path)
