#!/usr/bin/env python3
"""gimpcraft-flatpak-names.py — The menu entry, icons and description, with the names a Flatpak needs.

usage:   gimpcraft-flatpak-names.py <files directory> <id> <version>
used_by: gimpcraft-flatpak.sh
rules:   all three must have the ID as their name, or the menu does not get them
agent:   claude-opus-5-6 | anthropic | 2026-12-30 | flatpak | created
"""

import datetime
import glob
import os
import re
import shutil
import sys
import xml.etree.ElementTree as ET

files, app_id, version = sys.argv[1:]
share = os.path.join(files, 'share')
usr = os.path.join(files, 'lib', 'gimpcraft', 'usr', 'share')


def only(pattern):
    found = glob.glob(os.path.join(usr, pattern))
    if len(found) != 1:
        sys.exit('%s: expected one file, found %s' % (pattern, found))
    return found[0]


# ---- Menu entry
source = only('applications/org.gimp.GIMP*.desktop')
old_id = os.path.basename(source)[:-len('.desktop')]
lines = []
with open(source, encoding='utf-8') as file:
    for line in file:
        if line.startswith(('Name[', 'TryExec=', 'X-AppImage-', '#')):
            continue
        for key, value in (('Name', 'GIMPCraft'), ('Exec', 'gimpcraft %U'), ('Icon', app_id),
                           ('StartupWMClass', app_id)):
            if line.startswith(key + '='):
                line = '%s=%s\n' % (key, value)
        lines.append(line)
with open(os.path.join(share, 'applications', app_id + '.desktop'), 'w', encoding='utf-8') as file:
    file.writelines(lines)

# ---- Icons. The sizes are enough, and an SVG is refused where the loader for it is not installed
icons = 0
for path in glob.glob(os.path.join(usr, 'icons', 'hicolor', '*', 'apps', old_id + '.png')):
    folder = os.path.join(share, 'icons', 'hicolor', path.split(os.sep)[-3], 'apps')
    if '@' in folder or not re.search(r'\d+x\d+$', os.path.dirname(folder)):
        continue
    os.makedirs(folder, exist_ok=True)
    shutil.copy(path, os.path.join(folder, app_id + os.path.splitext(path)[1]))
    icons += 1
if not icons:
    sys.exit('There is no icon')

# ---- Description for the software centers
tree = ET.parse(only('metainfo/%s*.xml' % old_id))
root = tree.getroot()
root.find('id').text = app_id
for name in root.findall('name'):
    if name.attrib:
        root.remove(name)
    else:
        name.text = 'GIMPCraft'
for launchable in root.findall('launchable'):
    launchable.text = app_id + '.desktop'
releases = root.find('releases')
if releases is not None:
    releases.clear()
    ET.SubElement(releases, 'release', version=version, date=datetime.date.today().isoformat())
tree.write(os.path.join(share, 'metainfo', app_id + '.metainfo.xml'), encoding='UTF-8', xml_declaration=True)
