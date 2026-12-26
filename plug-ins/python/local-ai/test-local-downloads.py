#!/usr/bin/env python3
"""Tests for local_downloads.py. Needs neither GIMP nor a model: python3 test-local-downloads.py"""

import os
import sys
import tempfile
import unittest
from unittest import mock

sys.dont_write_bytecode = True
import fill_engine as fe
import local_downloads as ld
import qwen_engine as qe

CHAT = 'Qwen3.5-4B-Q4_K_M.gguf'
FLUX = ('flux-2-klein-4b-Q8_0.gguf', 'Qwen3-4B-Q4_K_M.gguf', 'flux2-vae.safetensors')
CHAT_EXE = 'llama-server.exe' if qe.WINDOWS else 'llama-server'


class Downloads(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.home, self.own = temp.name, os.path.join(temp.name, 'own')
        os.makedirs(self.own)
        env = {'HOME': temp.name, 'USERPROFILE': temp.name, 'APPDATA': temp.name, 'LOCALAPPDATA': temp.name,
               'XDG_DATA_HOME': temp.name, 'PATH': ''}
        for patch in (mock.patch.dict(os.environ, env), mock.patch.object(qe, 'server_models', return_value=[]),
                      mock.patch.object(qe, 'vram_gb', return_value=8)):
            patch.start()
            self.addCleanup(patch.stop)
        for name in ('HF_HOME', 'HF_HUB_CACHE'):
            os.environ.pop(name, None)

    def put(self, *path, size=2000000):
        path = os.path.join(*path)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f:
            f.write(b'GGUF')
            f.truncate(size)
        os.chmod(path, 0o755)
        return path

    def install_fill(self):
        for name in FLUX:
            self.put(self.own, 'models', name)
        self.put(self.own, 'fill-engine', 'bin', fe.SD_EXE)

    def test_nothing_is_there(self):
        needed, installed, name = ld.status(self.own, 'fill')
        self.assertEqual((needed, installed, name), (7170, 0, 'FLUX.2 klein 4B'))
        self.assertEqual(ld.status(self.own, 'chat')[:2], (2800, 0))

    def test_the_qwen_of_ai_fill_is_not_the_assistant(self):
        self.install_fill()
        self.assertEqual(ld.status(self.own, 'fill')[:2], (0, 8))
        self.assertEqual(ld.status(self.own, 'chat')[:2], (2800, 0))

    def test_remove_only_its_own(self):
        self.install_fill()
        chat = self.put(self.own, 'models', CHAT)
        engine = self.put(self.own, 'engine', CHAT_EXE)
        self.put(self.own, 'models', FLUX[0] + '.part')
        self.put(self.own, 'sd-master-bin.zip.part')
        self.assertEqual(ld.status(self.own, 'chat')[:2], (0, 4))
        ld.remove(self.own, 'fill')
        self.assertEqual(os.listdir(os.path.join(self.own, 'models')), [CHAT])
        self.assertEqual(sorted(os.listdir(self.own)), ['engine', 'models'])
        self.assertEqual(ld.status(self.own, 'fill')[:2], (7170, 0))
        ld.remove(self.own, 'chat')
        self.assertFalse(os.path.exists(chat) or os.path.exists(engine))
        ld.remove(self.own, 'chat')             # nothing left is not an error

    def test_models_of_other_programs_stay(self):
        other = [self.put(self.home, 'ComfyUI', 'models', name) for name in FLUX]
        self.put(self.own, 'fill-engine', fe.SD_EXE)
        self.assertEqual(ld.status(self.own, 'fill')[:2], (0, 2))
        ld.remove(self.own, 'fill')
        self.assertTrue(all(map(os.path.exists, other)))

    def test_install_reports_one_way(self):
        seen = []

        def fake(*args, **_api):
            progress = args[-2]
            progress(1, 2)
            progress(2, 2)

        with mock.patch.object(qe, 'download_engine', fake), mock.patch.object(qe, 'download_model', fake):
            ld.install(self.own, 'chat', seen.append, lambda: False)
        self.assertEqual(seen, sorted(seen))
        self.assertAlmostEqual(seen[-1], 1.0)


if __name__ == '__main__':
    unittest.main()
