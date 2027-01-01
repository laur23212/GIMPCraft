#!/usr/bin/env python3
"""Tests of template_store.py and storage.py, with a small GitHub on this computer.

exports: none
used_by: plug-ins/python/local-ai/meson.build
rules:   never downloads from the internet
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | storage | created
"""

import hashlib
import http.server
import importlib.util
import json
import os
import shutil
import sys
import tempfile
import threading
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import storage                          # noqa: E402
import template_store as ts             # noqa: E402

TEMPLATES = os.path.join(HERE, '..', '..', '..', 'design-templates')
FILES = {'card/one.xcf.xz': b'one' * 100, 'card/two.xcf.xz': b'two' * 50, 'pictures/a.jpg': b'a' * 1000,
         'pictures/both.jpg': b'b' * 2000}
USES = {'card/one': ['a.jpg', 'both.jpg'], 'card/two': ['both.jpg']}


class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *_args):
        pass


class StoreTest(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.folder)
        self.packaged, self.own, self.web = (os.path.join(self.folder, name) for name in ('packaged', 'own', 'web'))
        os.makedirs(self.packaged)
        with open(os.path.join(self.packaged, 'catalogue.json'), 'w') as file:
            json.dump({'templates': USES, 'files': {name: [len(data), hashlib.sha256(data).hexdigest()]
                                                    for name, data in FILES.items()}}, file)
        self.publish('master')
        server = http.server.ThreadingHTTPServer(
            ('127.0.0.1', 0), lambda *args: Quiet(*args, directory=self.web))
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        self.store = ts.Store(self.own, self.packaged, 'http://127.0.0.1:%d/' % server.server_port)

    def publish(self, version, files=FILES, root=None):
        for name, data in files.items():
            path = os.path.join(root or os.path.join(self.web, version, 'design-templates'), name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'wb') as file:
                file.write(data)

    def test_get_and_delete(self):
        store, steps = self.store, []
        self.assertFalse(store.is_here('card/one'))
        store.get(['card/one', 'card/two'], lambda done, whole: steps.append((done, whole)))
        self.assertTrue(store.is_here('card/one') and store.is_here('card/two'))
        self.assertEqual(steps[-1], (3450, 3450))
        self.assertEqual(store.used('card/one'), store.size('card/one'))
        # really gone, but the photo that the other one needs is still there
        self.assertEqual(store.delete(['card/one']), 1300)
        self.assertEqual(store.deleted(), {'card/one'})
        self.assertIsNone(store.find('pictures/a.jpg'))
        self.assertTrue(store.is_here('card/two'))
        self.assertEqual(store.delete(['card/two']), 2150)
        left = [name for _root, _dirs, files in os.walk(self.own) for name in files]
        self.assertEqual(left, ['deleted.txt'])
        store.get(['card/one'])
        self.assertTrue(store.is_here('card/one'))
        self.assertEqual(store.deleted(), {'card/two'})

    def test_packaged(self):
        """Where the program can be changed, as on Windows, they are deleted there"""
        self.publish('', root=self.packaged)
        self.assertTrue(self.store.is_here('card/one'))
        self.store.delete(['card/one', 'card/two'])
        self.assertEqual([name for name in FILES if os.path.exists(os.path.join(self.packaged, name))], [])

    def test_only_what_is_known(self):
        outside = os.path.join(self.folder, 'mine.xcf.xz')
        open(outside, 'w').close()
        self.assertEqual(self.store.delete(['../mine', '', 'nothing']), 0)
        self.store.get(['../mine'])
        self.assertTrue(os.path.exists(outside))
        self.assertEqual(self.store.deleted(), set())

    def test_damaged(self):
        self.publish('master', {'card/two.xcf.xz': b'something else'})
        self.store.delete(['card/one', 'card/two'])
        with self.assertRaises(OSError):
            self.store.get(['card/two'])
        self.assertIsNone(self.store.find('card/two.xcf.xz'))
        self.assertIn('card/two', self.store.deleted())
        # the files of this version are looked at first
        self.publish('v9.9.9')
        with open(os.path.join(self.packaged, 'version.txt'), 'w') as file:
            file.write('9.9.9\n')
        self.store.get(['card/two'])
        self.assertTrue(self.store.is_here('card/two'))

    def test_no_internet_and_stop(self):
        with self.assertRaises(ts.Stopped):
            self.store.get(['card/one'], stopped=lambda: True)
        self.store.source = 'http://127.0.0.1:9/'
        with self.assertRaises(OSError):
            self.store.get(['card/one'])
        self.assertFalse(os.path.exists(os.path.join(self.own, 'card', 'one.xcf.xz')))


class CatalogueTest(unittest.TestCase):
    @unittest.skipUnless(os.path.isfile(os.path.join(TEMPLATES, 'make-catalogue.py')), 'not in the source')
    def test_is_new(self):
        spec = importlib.util.spec_from_file_location('make_catalogue', os.path.join(TEMPLATES, 'make-catalogue.py'))
        maker = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(maker)
        made, there = maker.make(), maker.read()
        changed = [key for part in made for key in set(made[part]) | set(there[part])
                   if made[part].get(key) != there[part].get(key)]
        self.assertEqual(changed, [], 'run design-templates/make-catalogue.py')


class StorageTest(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.folder)
        self.places = storage.Places(*(os.path.join(self.folder, name) for name in ('gimp', 'data', 'cache')))

    def write(self, *path, size=1000):
        path = os.path.join(self.folder, *path)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as file:
            file.write(b'x' * size)
        return path

    def items(self):
        return {item.id: item for item in storage.look(self.places, None)}

    def test_all_is_counted_once(self):
        self.write('data', 'GIMPCraft', 'models', 'ben2-base-fp16.onnx', size=5000)
        self.write('data', 'GIMPCraft', 'models', 'somebody-elses.bin', size=70)
        model = self.write('gimp', 'local-ai', 'models', 'fill-dreamshaper-unet.safetensors', size=9000)
        twin = os.path.join(self.folder, 'gimp', 'local-ai', 'folders', 'dreamshaper', 'unet', 'model.safetensors')
        os.makedirs(os.path.dirname(twin))
        os.link(model, twin)
        self.write('gimp', 'local-ai', 'models', 'Writer-9B-Q4_K_M.gguf', size=3000)
        self.write('cache', 'GIMPCraft', 'pictures', 'a.jpg', size=200)
        self.write('gimp', 'sessionrc', size=10)
        items = self.items()
        self.assertEqual(items['select-subject'].bytes, 5000)
        self.assertEqual(items['fill'].bytes, 9000)             # two names, one file
        self.assertEqual(items['chat'].bytes, 3000)
        self.assertEqual(items['cache'].bytes, 200)
        self.assertEqual(sum(item.bytes for item in items.values()), 5000 + 70 + 9000 + 3000 + 200 + 10)
        # removing it frees both names
        storage.remove(self.places, items['fill'])
        self.assertFalse(os.path.exists(model) or os.path.exists(twin))
        storage.remove(self.places, items['select-subject'])
        storage.remove(self.places, items['cache'])
        left = self.items()
        self.assertEqual(sorted(left), ['chat', 'settings'])
        self.assertEqual(sum(item.bytes for item in left.values()), 70 + 3000 + 10)

    def test_settings_stay(self):
        self.write('gimp', 'sessionrc')
        with self.assertRaises(ValueError):
            storage.remove(self.places, self.items()['settings'])


if __name__ == '__main__':
    unittest.main()
