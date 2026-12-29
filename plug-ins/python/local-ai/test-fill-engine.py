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
if '--list-devices' in a:
    print(open(os.path.join(os.path.dirname(a[0]), 'devices')).read()); sys.exit()
json.dump(a, open(os.path.join(os.path.dirname(a[0]), 'args.json'), 'w'))
if 'fail' in a[a.index('-p') + 1]:
    print('[ERROR] out of memory'); sys.exit(1)
if 'weak' in a[a.index('-p') + 1] and 'vulkan' in ' '.join(a).lower():
    print('[ERROR] device lost'); sys.exit(1)
steps = int(a[a.index('--steps') + 1])
strength = float(a[a.index('--strength') + 1]) if '--strength' in a else 1
if strength < 1:                # as in sd-cli's image.cpp
    steps = min(steps - 1, int(steps * strength)) + 1
print('|==| 10/10 - loading')
print('\\r|##| %%d/%%d - 1.26GB/s' %% (steps, steps))
print('|==| %%d/%%d - 2.05it/s' %% (steps, steps))
for i in range(int(a[a.index('-b') + 1])):
    print('[INFO] image.cpp:861 - generating image: %%d/%%s - seed 7' %% (i + 1, a[a.index('-b') + 1]), flush=True)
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


    def test_a_square_around_a_face(self):
        self.assertEqual(fe.face_crop((1000, 1000, 200, 300), 6000, 4000), (838, 888, 525, 525, 528, 528))
        self.assertEqual(fe.face_crop((1000, 1000, 2000, 3000), 6000, 4000, slow=True)[4:], (592, 448))
        for face in ((0, 0, 30, 30), (-20, -10, 300, 200), (5900, 3900, 200, 200), (0, 0, 6000, 4000)):
            x, y, w, h, model_w, model_h = fe.face_crop(face, 6000, 4000)
            self.assertTrue(0 <= x and 0 <= y and x + w <= 6000 and y + h <= 4000)
            self.assertEqual((model_w % 16, model_h % 16), (0, 0))
            self.assertTrue(256 <= model_w <= 1100 and 256 <= model_h <= 1100)


# As sd-cli prints them.
INTEGRATED = ('ggml_vulkan: Found 1 Vulkan devices:\n'
              'ggml_vulkan: 0 = Intel(R) UHD Graphics (Intel) | uma: 1 | fp16: 1 | bf16: 0\n'
              'Vulkan0\tIntel(R) UHD Graphics\nCPU\tIntel(R) Core(TM) i5\n')
BOTH = ('ggml_vulkan: 0 = AMD Radeon Graphics (RADV RENOIR) (radv) | uma: 1 | fp16: 1\n'
        'ggml_vulkan: 1 = NVIDIA GeForce RTX 3050 Laptop GPU (NVIDIA) | uma: 0 | fp16: 1\n'
        'Vulkan0\tAMD Radeon Graphics (RADV RENOIR)\nVulkan1\tNVIDIA GeForce RTX 3050 Laptop GPU\nCPU\tAMD\n')
CARD = 'ggml_vulkan: 0 = NVIDIA (NVIDIA) | uma: 0 | fp16: 1\nVulkan0\tNVIDIA\nCPU\tAMD\n'
NOTHING = 'CPU\tIntel(R) Core(TM) i5\n'


class Devices(unittest.TestCase):
    def test_what_there_is(self):
        self.assertEqual(fe.read_devices(INTEGRATED), ('integrated', 'Vulkan0'))
        self.assertEqual(fe.read_devices(BOTH), ('card', 'Vulkan1'))        # never the one of the processor
        self.assertEqual(fe.read_devices(CARD), ('card', ''))
        self.assertEqual(fe.read_devices(NOTHING), ('processor', 'cpu'))

    def test_the_processor_is_the_last_resort(self):
        self.assertEqual([options[1] for options in fe.device_options(fe.read_devices(INTEGRATED))],
                         ['te=cpu,vae=cpu,diffusion=Vulkan0', 'cpu'])
        self.assertEqual(len(fe.device_options(fe.read_devices(BOTH))), 1)
        self.assertNotIn('--offload-to-cpu', sum(fe.device_options(fe.read_devices(INTEGRATED)), []))


class Prompts(unittest.TestCase):
    def test_the_panel_has_the_same_smiles(self):
        path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..',
                            'app', 'display', 'gimpaismile.c')
        with open(path, encoding='utf-8') as f:
            panel = re.findall(r'^  \{ "(\w+)", +"(\w+)", +N_', f.read(), re.M)
        self.assertEqual(panel, [(who, how) for who, smiles in fe.SMILES.items() for how in smiles])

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

    def devices(self, text):
        with open(os.path.join(self.own, 'fill-engine', 'bin', 'devices'), 'w') as f:
            f.write(text)
        fe._computer.clear()

    def args(self):
        with open(os.path.join(self.own, 'fill-engine', 'bin', 'args.json')) as f:
            return json.load(f)

    @unittest.skipIf(qe.WINDOWS, 'the stand-in is a script')
    def test_without_a_card(self):
        self.install('flux')
        slow = os.path.join(self.own, fe.SLOW_FILE)
        for text, backend, is_slow in ((INTEGRATED, 'te=cpu,vae=cpu,diffusion=Vulkan0', True),
                                       (NOTHING, 'cpu', True), (BOTH, 'Vulkan1', False)):
            self.devices(text)
            seen = []
            fe.Filler(self.own).smile('p.png', (512, 512), 'animal', 'big', 7, self.own, seen.append)
            args = self.args()
            self.assertEqual(args[args.index('--backend') + 1], backend)
            self.assertEqual((fe.is_slow(self.own), os.path.exists(slow)), (is_slow, is_slow))
            self.assertEqual(seen[-4:], [0.25, 0.5, 0.75, 1.0])
        self.assertEqual(fe.area_for('flux', (), True), fe.SLOW_AREA)

    def test_no_libraries_of_the_package(self):
        package = {'APPDIR': '/tmp/.mount_x', 'LD_PRELOAD': '/tmp/.mount_x/usr/lib/libwayland-client.so.0',
                   'LD_LIBRARY_PATH': '/tmp/.mount_x/usr/lib' + os.pathsep + '/opt/own'}
        with mock.patch.dict(os.environ, package):
            env = qe.library_env('/engine')
        self.assertNotIn('LD_PRELOAD', env)
        self.assertEqual(env['LD_LIBRARY_PATH'], '/engine' + os.pathsep + '/opt/own')
        with mock.patch.dict(os.environ, {'LD_PRELOAD': 'mine.so', 'LD_LIBRARY_PATH': ''}):
            os.environ.pop('APPDIR', None)
            env = qe.library_env('/engine')
        self.assertEqual((env['LD_PRELOAD'], env['LD_LIBRARY_PATH']), ('mine.so', '/engine'))

    @unittest.skipIf(qe.WINDOWS, 'the stand-in is a script')
    def test_too_weak_graphics_go_on_with_the_processor(self):
        self.install('flux')
        self.devices(INTEGRATED)
        results = fe.Filler(self.own).run('flux', 'p.png', 'm.png', (512, 512), 'weak', 2, 7, self.own)
        self.assertEqual(len(results), 2)
        args = self.args()
        self.assertEqual(args[args.index('--backend') + 1], 'cpu')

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
