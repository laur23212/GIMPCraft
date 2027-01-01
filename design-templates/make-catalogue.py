#!/usr/bin/env python3
"""Writes catalogue.json: which files each template needs, how large they are, and their checksums.

exports: read(), make()
used_by: whoever changes a template runs it again. test-template-store.py checks that this was not forgotten
related: plug-ins/python/local-ai/template_store.py downloads and deletes what is in this list
rules:   the photos of a template are named in the XCF file, in the parasites "gimpcraft-picture"
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | storage | created
"""

import hashlib
import json
import lzma
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
FILE = os.path.join(HERE, 'catalogue.json')
NOTE = b'gimpcraft-picture\0'


def pictures(data):
    """The names of the photos that gimpdesigns.c puts into it"""
    found = set()
    for match in re.finditer(re.escape(struct.pack('>I', len(NOTE)) + NOTE), data):
        _flags, size = struct.unpack_from('>II', data, match.end())
        found.add(data[match.end() + 8:match.end() + 8 + size].rstrip(b'\0').decode())
    return sorted(found)


def make():
    files, templates = {}, {}

    def add(path):
        with open(os.path.join(HERE, *path.split('/')), 'rb') as file:
            data = file.read()
        files[path] = [len(data), hashlib.sha256(data).hexdigest()]
        return data

    for folder in sorted(os.listdir(HERE)):
        if not os.path.isdir(os.path.join(HERE, folder)) or folder in ('pictures', 'fonts'):
            continue
        for name in sorted(os.listdir(os.path.join(HERE, folder))):
            if name.endswith('.xcf.xz'):
                path = folder + '/' + name
                used = pictures(lzma.decompress(add(path)))
                templates[path[:-len('.xcf.xz')]] = used
                for picture in used:
                    if 'pictures/' + picture not in files:
                        add('pictures/' + picture)
    return {'files': dict(sorted(files.items())), 'templates': templates}


def read():
    with open(FILE, encoding='utf-8') as file:
        return json.load(file)


if __name__ == '__main__':
    made = make()
    lines = [',\n'.join('  %s: %s' % (json.dumps(key), json.dumps(value)) for key, value in made[part].items())
             for part in ('files', 'templates')]
    with open(FILE, 'w', encoding='utf-8', newline='\n') as file:
        file.write('{"files": {\n%s\n },\n "templates": {\n%s\n }}\n' % tuple(lines))
    print('%d templates, %d files, %.1f MB' % (len(made['templates']), len(made['files']),
                                               sum(size for size, _sum in made['files'].values()) / 1e6))
    sys.exit(0)
