#!/usr/bin/env python3
"""Tests for fill_engine.py. Needs neither GIMP nor a model: python3 test-fill-engine.py"""

import json
import os
import re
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
strength = float(a[a.index('--strength') + 1]) if '--strength' in a else 1
if strength < 1:                # as in sd-cli's image.cpp
    steps = min(steps - 1, int(steps * strength)) + 1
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


    def test_whole_layer(self):
        for width, height in ((6000, 4000), (100, 100), (3000, 20), (1, 1), (1080, 1920)):
            for model in fe.MODELS.values():
                w, h = fe.whole_size(width, height, model.area)
                self.assertEqual((w % 16, h % 16), (0, 0))
                self.assertTrue(256 <= w <= 2048 and 256 <= h <= 2048)
        self.assertEqual(fe.whole_size(6000, 4000, 1024 * 1024), (1248, 832))


class Prompts(unittest.TestCase):
    def test_all_styles_and_amounts(self):
        for model in fe.MODELS:
            self.assertEqual(list(fe.MODELS[model].amounts), ['little', 'medium', 'lot'])
            for style in fe.STYLES:
                for amount in fe.MODELS[model].amounts:
                    self.assertIn('a red hat', fe.reimagine_prompt(model, style, amount, ' a red hat. '))

    def test_fill(self):
        self.assertEqual(fe.fill_prompt('flux', '  '), fe.MODELS['flux'].empty)
        self.assertEqual(fe.fill_prompt('sdxl', 'a red vase.'), 'a red vase')
        self.assertTrue(fe.fill_prompt('flux', 'a red vase').startswith('Add a red vase. '))
        self.assertTrue(fe.fill_prompt('flux', 'Replace it with a vase.').startswith('Replace it with a vase. '))

    def test_only_words(self):
        self.assertEqual(fe.reimagine_prompt('sdxl', '', 'medium', 'a castle'), 'a castle')
        self.assertTrue(fe.reimagine_prompt('flux', '', 'little', 'Make it a castle.').startswith('Make it a castle. Keep'))

    def test_the_panel_has_the_same_styles(self):
        path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..',
                            'app', 'display', 'gimpreimaginebox.c')
        with open(path, encoding='utf-8') as f:
            panel = re.findall(r'^  \{ "(\w+)", +N_\("([^"]+)"\), +(?:TRUE|FALSE)', f.read(), re.M)
        self.assertEqual(panel, [(key, style[0]) for key, style in fe.STYLES.items()])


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
            name = fe.PARTS[part][4] or names[part]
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

    def test_references_on_a_small_card_use_fewer_pixels(self):
        for memory, expected in ((4, 768 * 768), (8, 1024 * 1024)):
            with mock.patch.object(qe, 'vram_gb', return_value=memory):
                self.assertEqual(fe.area_for('flux', ['one.png']), expected)
                self.assertEqual(fe.area_for('flux', []), 1024 * 1024)

    @unittest.skipIf(qe.WINDOWS, 'the stand-in is a script')
    def test_reference_pictures(self):
        for key, model in fe.MODELS.items():
            self.install(key)
            fe.Filler(self.own).run(key, 'p.png', 'm.png', (512, 512), 'a red hat', 1, 7, self.own,
                                    references=('one.png', 'two.png'))
            with open(os.path.join(self.own, 'fill-engine', 'bin', 'args.json')) as f:
                args = json.load(f)
            given = [os.path.basename(args[i + 1]) for i, arg in enumerate(args) if arg == '-r']
            self.assertEqual(given, ['p.png', 'one.png', 'two.png'] if model.edits else [])
            self.assertEqual('pictures 2 and 3' in args[args.index('-p') + 1], model.edits)

    @unittest.skipIf(qe.WINDOWS, 'the stand-in is a script')
    def test_words_get_stronger_guidance(self):
        self.install('dreamshaper')
        for words, guidance, negative in (('a unicorn', '9', False), (' . ', '6', True)):
            fe.Filler(self.own).run('dreamshaper', 'p.png', 'm.png', (512, 512), words, 1, 7, self.own)
            with open(os.path.join(self.own, 'fill-engine', 'bin', 'args.json')) as f:
                args = json.load(f)
            self.assertEqual(args[args.index('--cfg-scale') + 1], guidance)
            self.assertEqual('-n' in args, negative)

    @unittest.skipIf(qe.WINDOWS, 'the stand-in is a script')
    def test_reimagine(self):
        for key, model in fe.MODELS.items():
            self.install(key)
            for name, amount in model.amounts.items():
                seen = []
                out = fe.Filler(self.own).reimagine(key, 'p.png', (512, 768), 'oil', name, '', 2, 7, self.own,
                                                    seen.append)
                self.assertEqual(len(out), 2)
                self.assertEqual((len(seen) > 0, seen[-1]), (True, 1.0))
                self.assertEqual(seen, sorted(seen))
                with open(os.path.join(self.own, 'fill-engine', 'bin', 'args.json')) as f:
                    args = json.load(f)
                self.assertEqual(('-i' in args, '-r' in args, '--mask' in args), (amount.start, model.edits, amount.start and not model.edits))
                self.assertEqual('-m' in args, not model.edits)
                self.assertEqual(args.count('--steps'), 1)

    @unittest.skipIf(qe.WINDOWS, 'the stand-in is a script')
    def test_large_models_work_in_tiles_on_a_small_card(self):
        for key, vram, tiles in (('flux', 4, True), ('sdxl', 4, True), ('flux', 0, True), ('flux', 8, False),
                                 ('dreamshaper', 4, False)):
            self.install(key)
            with mock.patch.object(qe, 'vram_gb', return_value=vram):
                fe.Filler(self.own).run(key, 'p.png', 'm.png', (512, 512), '', 1, 7, self.own)
            with open(os.path.join(self.own, 'fill-engine', 'bin', 'args.json')) as f:
                self.assertEqual('--vae-tiling' in json.load(f), tiles, (key, vram))

    def test_references_need_a_model_that_can_look(self):
        self.install('dreamshaper')
        self.assertEqual(fe.model_for_references(self.own, 'dreamshaper'), 'flux')
        self.assertEqual(fe.model_for_references(self.own, 'flux'), 'flux')
        self.assertTrue(fe.missing(self.own, 'flux')[0])
        self.install('flux')
        self.assertEqual(fe.model_for_references(self.own, 'sdxl'), 'flux')

    def test_a_small_card_gets_the_small_model(self):
        for vram, model in ((0, 'flux'), (4, 'dreamshaper'), (8, 'flux')):
            with mock.patch.object(qe, 'vram_gb', return_value=vram):
                self.assertEqual(fe.recommend_model(self.own), model)
        self.install('sdxl')
        with mock.patch.object(qe, 'vram_gb', return_value=4):
            self.assertEqual(fe.recommend_model(self.own), 'sdxl')

    @unittest.skipIf(qe.WINDOWS, 'the stand-in is a script')
    def test_failure_says_why(self):
        self.install('flux')
        with self.assertRaisesRegex(fe.LocalAiError, 'out of memory'):
            fe.Filler(self.own).run('flux', 'p.png', 'm.png', (512, 512), 'fail', 1, 7, self.own)


if __name__ == '__main__':
    unittest.main()
