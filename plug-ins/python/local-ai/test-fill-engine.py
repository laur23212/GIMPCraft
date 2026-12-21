#!/usr/bin/env python3
"""Tests for fill_engine.py. Needs neither GIMP nor a model: python3 test-fill-engine.py"""

import json
import os
import sys
import tempfile
import unittest
from unittest import mock

sys.dont_write_bytecode = True
import fill_engine as fe
import qwen_engine as qe

# Stands in for sd-cli: keeps its arguments, shows progress and writes the results.
FAKE = '''\
#!%s
import json, os, sys
a = sys.argv
json.dump(a, open(os.path.join(os.path.dirname(a[0]), 'args.json'), 'w'))
if 'fail' in a[a.index('-p') + 1]:
    print('[ERROR] out of memory'); sys.exit(1)
steps = int(a[a.index('--steps') + 1])
print('|==| 10/10 - loading')
for i in range(int(a[a.index('-b') + 1])):
    for step in range(1, steps + 1):
        print('\\r|==> | %%d/%%d - 1.0s/it' %% (step, steps), end='', flush=True)
    open(a[a.index('-o') + 1] %% i, 'w').close()
''' % sys.executable


class Geometry(unittest.TestCase):
    def check(self, bounds, width, height):
        for model in fe.MODELS.values():
            x, y, w, h, model_w, model_h = fe.crop_for(bounds, width, height, model.area)
            x1, y1, x2, y2 = bounds
            self.assertTrue(0 <= x <= x1 and 0 <= y <= y1 and x2 <= x + w <= width and y2 <= y + h <= height)
            self.assertEqual((model_w % 16, model_h % 16), (0, 0))
            self.assertLessEqual(model_w * model_h, model.area * 1.1)
        return x, y, w, h

    def test_crops(self):
        self.check((100, 100, 200, 200), 6000, 4000)
        self.check((0, 0, 6000, 4000), 6000, 4000)
        self.check((5990, 3990, 6000, 4000), 6000, 4000)
        self.check((10, 10, 20, 20), 40, 3000)
        self.check((0, 0, 1, 1), 1, 1)

    def test_small_selection_gets_context(self):
        _x, _y, w, h = self.check((3000, 2000, 3020, 2020), 6000, 4000)
        self.assertEqual((w, h), (fe.MIN_CROP, fe.MIN_CROP))


class Engine(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.own = os.path.join(temp.name, 'own')
        os.makedirs(self.own)
        env = {'HOME': temp.name, 'USERPROFILE': temp.name, 'APPDATA': temp.name, 'LOCALAPPDATA': temp.name,
               'XDG_DATA_HOME': temp.name, 'PATH': ''}
        patch = mock.patch.dict(os.environ, env)
        patch.start()
        self.addCleanup(patch.stop)
        for name in ('HF_HOME', 'HF_HUB_CACHE'):
            os.environ.pop(name, None)

    def install(self, model):
        names = {'flux': 'flux-2-klein-4b-Q8_0.gguf', 'qwen': 'Qwen3-4B-Q4_K_M.gguf',
                 'flux-vae': 'flux2-vae.safetensors'}
        os.makedirs(os.path.join(self.own, 'models'), exist_ok=True)
        for part in fe.MODELS[model].files.values():
            name = names.get(part) or os.path.basename(fe.PARTS[part][2]).replace('\\', '').strip('^$')
            open(os.path.join(self.own, 'models', name), 'w').close()
        exe = os.path.join(self.own, 'fill-engine', 'bin', fe.SD_EXE)
        os.makedirs(os.path.dirname(exe), exist_ok=True)
        with open(exe, 'w') as f:
            f.write(FAKE)

    def test_missing_then_installed(self):
        for model in fe.MODELS:
            names, size = fe.missing(self.own, model)
            self.assertIn('engine', names)
            self.assertGreater(size, 1)
        self.assertEqual(fe.pick_model(self.own), 'flux')
        for model in fe.MODELS:
            self.install(model)
            self.assertEqual(fe.missing(self.own, model), ([], 0))
            fe.save_choice(self.own, model)
            self.assertEqual(fe.pick_model(self.own), model)

    def test_other_qwen_files_are_not_taken(self):
        os.makedirs(os.path.join(self.own, 'models'))
        for name in ('Qwen3-4B-Embedding-Q8_0.gguf', 'Qwen3.5-4B-Q4_K_M.gguf', 'Qwen3-VL-4B-Q4_K_M.gguf'):
            open(os.path.join(self.own, 'models', name), 'w').close()
        self.assertEqual(fe.find_parts(self.own), {})

    @unittest.skipIf(qe.WINDOWS, 'the stand-in is a script')
    def test_run(self):
        for key, model in fe.MODELS.items():
            self.install(key)
            seen = []
            out = fe.Filler(self.own).run(key, 'p.png', 'm.png', (512, 768), ' ', 2, 7, self.own, seen.append)
            self.assertEqual(len(out), 2)
            self.assertEqual(len(seen) and seen[-1], 1.0)
            self.assertEqual(seen, sorted(seen))
            with open(os.path.join(self.own, 'fill-engine', 'bin', 'args.json')) as f:
                args = json.load(f)
            self.assertEqual(args[args.index('-p') + 1], model.empty)
            self.assertEqual('-r' in args, model.edits)

    @unittest.skipIf(qe.WINDOWS, 'the stand-in is a script')
    def test_failure_says_why(self):
        self.install('flux')
        with self.assertRaisesRegex(fe.LocalAiError, 'out of memory'):
            fe.Filler(self.own).run('flux', 'p.png', 'm.png', (512, 512), 'fail', 1, 7, self.own)


if __name__ == '__main__':
    unittest.main()
