#!/usr/bin/env python3
"""Tests of template_package.py, and of design-templates/add-template.py with a copy of the lists.

exports: none
used_by: plug-ins/python/local-ai/meson.build
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | photo to template | created
"""

import json
import lzma
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import template_package as tp           # noqa: E402

ROOT = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
XCF, PNG = b'gimp xcf v011\0' + b'x' * 500, b'\x89PNG\r\n' + b'p' * 50
ABOUT = {'name': 'Bee "happy"', 'category': 'bookmarks', 'width': 400, 'height': 1200, 'fonts': ['Gloock Regular'],
         'texts': ['bee']}


class PackageTest(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.folder)
        for name, data in (('a.xcf', XCF), ('a.png', PNG)):
            with open(self.path(name), 'wb') as file:
                file.write(data)

    def path(self, *names):
        return os.path.join(self.folder, *names)

    def write(self, **more):
        tp.write(self.path('bee' + tp.ENDING), self.path('a.xcf'), self.path('a.png'), dict(ABOUT, **more))
        return self.path('bee' + tp.ENDING)

    def test_it_comes_back(self):
        about, xcf, preview = tp.read(self.write())
        self.assertEqual((xcf, preview), (XCF, PNG))
        self.assertEqual(about['name'], 'Bee happy')
        self.assertEqual(about['category'], 'bookmarks')
        self.assertFalse([name for name in os.listdir(self.folder) if name.endswith('.part')])

    def test_names(self):
        self.assertEqual(tp.clean_name('../../etc/passwd'), 'etc passwd')
        self.assertEqual(tp.clean_name('  Nuntă: Ana  &  Ion. '), 'Nuntă Ana & Ion')
        self.assertEqual(tp.clean_name('...'), 'Template')

    def test_others_are_refused(self):
        bad = self.path('bad.zip')
        for names in (('template.xcf',), tuple(tp.PARTS) + ('../evil.py',)):
            with zipfile.ZipFile(bad, 'w') as file:
                for name in names:
                    file.writestr(name, XCF)
            self.assertRaises(ValueError, tp.read, bad)
        with open(bad, 'wb') as file:
            file.write(b'no zip')
        self.assertRaises(ValueError, tp.read, bad)
        with open(self.path('a.png'), 'wb') as file:
            file.write(b'<html>')
        self.assertRaises(ValueError, tp.read, self.write())

    def test_note(self):
        self.assertEqual(tp.read_note(self.path('a.xcf')), {})
        tp.write_note(self.path('a.xcf'), 'wedding')
        self.assertEqual(tp.read_note(self.path('a.xcf')), {'category': 'wedding'})

    def test_baked_in(self):
        root, here = self.path('repo'), os.path.join('plug-ins', 'python', 'local-ai')
        lists = [os.path.join('app', 'widgets', 'gimpdesigns.c'), os.path.join(here, 'ready_designs.py'),
                 os.path.join('design-templates', 'meson.build')]
        for name in lists + [os.path.join(here, 'template_package.py'), os.path.join('design-templates', 'add-template.py'),
                             os.path.join('design-templates', 'make-catalogue.py')]:
            os.makedirs(os.path.dirname(os.path.join(root, name)), exist_ok=True)
            shutil.copy(os.path.join(ROOT, name), os.path.join(root, name))

        def texts():
            for name in lists:
                with open(os.path.join(root, name), encoding='utf-8') as file:
                    yield file.read()
        before = list(texts())

        def run(*more):
            return subprocess.run([sys.executable, os.path.join(root, 'design-templates', 'add-template.py'), self.write(),
                                   *more], capture_output=True, text=True)
        for more, path in (((), 'bookmark/bee-happy'), (('--name', 'Masa 7', '--category', 'wedding'), 'card/masa-7')):
            done = run(*more)
            self.assertEqual(done.returncode, 0, done.stderr)
            with lzma.open(os.path.join(root, 'design-templates', path + '.xcf.xz')) as file:
                self.assertEqual(file.read(), XCF)
            with open(os.path.join(root, 'design-templates', 'catalogue.json'), encoding='utf-8') as file:
                self.assertIn(path, json.load(file)['templates'])
        after = list(texts())
        added = [[line for line in new.splitlines() if line not in old.splitlines()] for old, new in zip(before, after)]
        self.assertEqual(added[0][-4:], ['  { "bookmark/bee-happy",', '    N_("Bee happy"), N_("Bookmark"), GIMP_DESIGN_BOOKMARK },',
                                    '  { "card/masa-7",', '    N_("Masa 7"), N_("Tall card"), GIMP_DESIGN_WEDDING }'])
        self.assertEqual(added[1], ["    ('card/masa-7', N_(\"Masa 7\"), N_(\"Tall card\"), 'wedding', False),",
                                    "    ('bookmark/bee-happy', N_(\"Bee happy\"), N_(\"Bookmark\"), 'bookmarks', False),"])
        compile(after[1], 'ready_designs.py', 'exec')
        last = re.search(r"'bookmark': *\[[^]]*('[^']+') \]", before[2])[1]
        self.assertIn(last + ", 'bee-happy' ]", after[2])
        self.assertNotEqual(run().returncode, 0)        # it is there already


if __name__ == '__main__':
    unittest.main()
