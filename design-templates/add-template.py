#!/usr/bin/env python3
"""Puts a template that somebody sent, NAME.gimpcraft.zip, among those of GIMPCraft.

exports: nothing, it is a program:   python3 add-template.py FILE.gimpcraft.zip [--name "..."] [--category wedding]
                                                             [--what "Table card"] [--folder card]
used_by: the creator of GIMPCraft
related: plug-ins/python/local-ai/template_package.py is the format. File > Save as a Template writes it
rules:   look at the template in GIMPCraft first: it comes from a stranger, so are its words and pictures right, and may
         everybody use them? This writes the files and adds the template to all three lists, then runs make-catalogue.py.
         It commits nothing.
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | photo to template | created
"""

import argparse
import json
import lzma
import os
import re
import subprocess
import sys
import unicodedata

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
LOCAL_AI = os.path.join(ROOT, 'plug-ins', 'python', 'local-ai')
sys.path.insert(0, LOCAL_AI)
import template_package

# category: (folder, what it is). These words are translated already. A card is named after its shape
PLACES = {'wedding': ('card', None), 'party': ('card', None), 'greeting': ('card', None), 'church': ('poster', "Poster"),
          'bookmarks': ('bookmark', "Bookmark"), 'covers': ('cover', "Book cover"), 'tickets': ('ticket', "Label"),
          'banners': ('banner', "Computer wallpaper"), 'plans': ('document', "A4 page"), 'work': ('document', "A4 page"),
          'brand': ('logo', "Logo"), 'social': ('instagram-post', "Instagram post"), 'video': ('thumbnail', "Video thumbnail"),
          'photos': ('collage', "Collage"), 'shop': ('business', "A4 page"), 'diplomas': ('diploma', "Wide A4 page"), 'degrees': ('diploma', "Wide A4 page"),
          'conference': ('poster', "Poster"), 'seating': ('sign', "Large sign"), 'baby': ('card', None), 'nursery': ('poster', "Poster"), 'school': ('poster', "Poster"), 'campus': ('document', "A4 page")}


def text_of(path):
    with open(path, encoding='utf-8') as file:
        return file.read()


def add(text, pattern, line, where):
    """line comes after the last match of pattern"""
    found = list(re.finditer(pattern, text, re.M | re.S))
    if not found:
        sys.exit('%s looks different now, add this by hand: %s' % (where, line))
    return text[:found[-1].end()] + line + text[found[-1].end():]


def card_of(about):
    width, height = (max(1, int(about.get(side) or 1)) for side in ('width', 'height'))
    if width > height:
        return "Wide card"
    return "Tall card" if height / width > 1.6 else "Card, 5 × 7 inches" if abs(height / width - 1.4) < 0.03 else "Small card"


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('file')
    for option in ('name', 'category', 'what', 'folder'):
        parser.add_argument('--' + option)
    options = parser.parse_args()
    try:
        about, xcf, preview = template_package.read(options.file)
    except (OSError, ValueError) as error:
        sys.exit(str(error))

    designs_path = os.path.join(ROOT, 'app', 'widgets', 'gimpdesigns.c')
    python_path = os.path.join(LOCAL_AI, 'ready_designs.py')
    meson_path = os.path.join(HERE, 'meson.build')
    designs, python, meson = map(text_of, (designs_path, python_path, meson_path))

    purposes = dict(re.findall(r'\{ "([a-z]+)", +(GIMP_DESIGN_[A-Z]+) *\}', designs))
    category = options.category or about['category']
    if category not in purposes:
        sys.exit('Which category? Add --category with one of: ' + ', '.join(sorted(purposes)))
    name = template_package.clean_name(options.name or about['name'])
    folder, what = PLACES.get(category, ('poster', "Poster"))
    folder, what = options.folder or folder, options.what or what or card_of(about)
    plain = unicodedata.normalize('NFKD', name).encode('ascii', 'ignore').decode().lower()
    file = re.sub(r'[^a-z0-9]+', '-', plain).strip('-') or 'template'
    path = '%s/%s' % (folder, file)
    target = os.path.join(HERE, folder, file)
    if os.path.exists(target + '.png') or "'%s'" % path in python:
        sys.exit('There is a template %s already, add --name' % path)

    words = [json.dumps(word, ensure_ascii=False) for word in (name, what)]
    python = add(python, r"^    \('[a-z-]+/[a-z0-9-]+', N_\([^\n]*'%s', (?:True|False)\),\n" % category if "'%s', False)" % category in python
                 else r"^    \('[a-z-]+/[a-z0-9-]+', N_\([^\n]*(?:True|False)\),\n",
                 "    ('%s', N_(%s), N_(%s), '%s', False),\n" % (path, *words, category), 'ready_designs.py')
    designs = add(designs, r'^static const GimpDesign designs\[\] =\n\{.*?(?=\n\};)',
                  '%s\n  { "%s",\n    N_(%s), N_(%s), %s }' % (',', path, *words, purposes[category]), 'gimpdesigns.c')
    designs = designs.replace(',,\n  { "%s"' % path, ',\n  { "%s"' % path)
    meson = add(meson, r"^  '%s': +\[[^\]]*'(?= *\])" % re.escape(folder), ", '%s'" % file, 'meson.build')

    os.makedirs(os.path.join(HERE, folder), exist_ok=True)
    with open(target + '.xcf.xz', 'wb') as out:
        out.write(lzma.compress(xcf, preset=9 | lzma.PRESET_EXTREME))
    with open(target + '.png', 'wb') as out:
        out.write(preview)
    for where, text in ((designs_path, designs), (python_path, python), (meson_path, meson)):
        with open(where, 'w', encoding='utf-8', newline='\n') as out:
            out.write(text)
    subprocess.run([sys.executable, os.path.join(HERE, 'make-catalogue.py')], check=True)

    print('Added %s: "%s", %d x %d' % (path, name, about.get('width', 0), about.get('height', 0)))
    print('Its fonts: ' + (', '.join(map(str, about.get('fonts', []))) or 'none'))
    print("""Now:
1. look at it in GIMPCraft: words, pictures, and whether these fonts are in design-templates/fonts
2. ONLY=%s with make-small.py, if it has large photos, then make-catalogue.py again
3. translate its name in po/ro.po and po-python/ro.po
4. run the test "designs", then commit""" % path)


if __name__ == '__main__':
    main()
