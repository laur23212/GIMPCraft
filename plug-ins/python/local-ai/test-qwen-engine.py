#!/usr/bin/env python3
"""Tests for qwen_engine.py. Needs neither GIMP nor a model: python3 test-qwen-engine.py"""

import hashlib
import http.server
import io
import json
import os
import sys
import tempfile
import threading
import unittest
import zipfile
from unittest import mock

sys.dont_write_bytecode = True
import qwen_engine as qe

# Stands in for llama-server: same arguments, /health and chat reply.
FAKE_SERVER = '''\
#!%s
import http.server, json, os, sys
if os.path.exists(sys.argv[0] + '.broken'):
    print('no graphics driver'); sys.exit(1)
class H(http.server.BaseHTTPRequestHandler):
    def send(self, code, data):
        self.send_response(code); self.end_headers(); self.wfile.write(json.dumps(data).encode())
    def do_GET(self): self.send(200, {})
    def do_POST(self):
        self.rfile.read(int(self.headers['Content-Length']))
        ok = self.headers['Authorization'] == 'Bearer ' + os.environ['LLAMA_API_KEY']
        self.send(200 if ok else 401, {'choices': [{'message': {'content': '<think>x</think>hello'}}]})
    def log_message(self, *a): pass
http.server.HTTPServer(('127.0.0.1', int(sys.argv[sys.argv.index('--port') + 1])), H).serve_forever()
''' % sys.executable


class Case(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.home = temp.name
        self.own = os.path.join(self.home, 'own')
        env = {'HOME': self.home, 'USERPROFILE': self.home, 'APPDATA': os.path.join(self.home, 'roaming'),
               'XDG_DATA_HOME': os.path.join(self.home, 'data'), 'XDG_CONFIG_HOME': os.path.join(self.home, 'config'),
               'PATH': ''}
        for patch in (mock.patch.dict(os.environ, env), mock.patch.object(qe, 'server_models', lambda: [])):
            patch.start()
            self.addCleanup(patch.stop)
        for name in ('HF_HOME', 'HF_HUB_CACHE', 'OLLAMA_MODELS'):
            os.environ.pop(name, None)

    def write(self, *path, data=b'x'):
        path = os.path.join(self.home, *path)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f:
            f.write(data)
        return path

    def dafin(self, *addons):
        """addons: ids, or (id, folder on another drive)."""
        entries = [{'id': a} if isinstance(a, str) else {'id': a[0], 'dir': a[1]} for a in addons]
        self.write(qe.dafin_data_dir(), 'addons', 'installed.json',
                   data=json.dumps({'schema': 1, 'addons': entries}).encode())

    def dafin_file(self, addon, *path):
        return self.write(qe.dafin_data_dir(), 'addons', addon, *path)


class Finding(Case):
    def test_nothing_installed(self):
        self.assertEqual(qe.find_models(self.own), [])
        self.assertEqual(qe.find_engines(self.own), [])
        self.assertIsNone(qe.pick_model([]))

    def test_dafin_models_here_and_on_another_drive(self):
        here = self.dafin_file('dafin.llm.qwen35-4b', 'models', 'llm', 'Qwen3.5-4B-Q4_K_M.gguf')
        there = self.write('ssd2', 'Dafin AI models', 'dafin.llm.qwen35-9b', 'Qwen3.5-9B-Q4_K_M.gguf')
        self.dafin('dafin.llm.qwen35-4b', ('dafin.llm.qwen35-9b', os.path.dirname(there)),
                   ('dafin.llm.qwen35-2b', os.path.join(self.home, 'unplugged')), 'tts.voices.dafin')
        found = qe.find_models(self.own)
        self.assertEqual([m.path for m in found], [here, there])
        self.assertEqual({m.source for m in found}, {'Dafin'})

    @unittest.skipIf(qe.WINDOWS, 'QSettings is the registry there')
    def test_model_picked_in_dafin_wins(self):
        for name in ('qwen35-2b', 'qwen35-4b'):
            self.dafin_file('dafin.llm.' + name, name + '.gguf')
        self.dafin('dafin.llm.qwen35-2b', 'dafin.llm.qwen35-4b')
        self.write('config', 'Dafin', 'Dafin.conf', data=b'[General]\nmodel=no\n[localAi]\nmodel=dafin.llm.qwen35-2b\n')
        self.assertEqual(qe.pick_model(qe.find_models(self.own), vram=8).name, 'qwen35-2b')

    def test_damaged_installed_json(self):
        for data in (b'{', b'[]', b'{"addons": [1, {"id": 2}, {"id": "a", "dir": 3}]}', b'\xff'):
            self.write(qe.dafin_data_dir(), 'addons', 'installed.json', data=data)
            self.assertEqual(qe.find_models(self.own), [])

    def test_other_folders_only_qwen_chat_models(self):
        vision = self.write('.lmstudio', 'models', 'a', 'b', 'Qwen3-VL-4B-Q4_K_M.gguf')
        mmproj = self.write('.lmstudio', 'models', 'a', 'b', 'mmproj-F16.gguf')
        self.write('.lmstudio', 'models', 'a', 'c', 'Llama-3-8B.gguf')
        self.write('.cache', 'huggingface', 'hub', 'x', 'Qwen3-Embedding-0.6B.gguf')
        first = self.write('.cache', 'huggingface', 'hub', 'x', 'Qwen4-35B-00001-of-00002.gguf')
        self.write('.cache', 'huggingface', 'hub', 'x', 'Qwen4-35B-00002-of-00002.gguf', data=b'xyz')
        found = {m.path: m for m in qe.find_models(self.own)}
        self.assertEqual(set(found), {vision, first})
        self.assertEqual(found[vision].mmproj, mmproj)
        self.assertEqual((found[first].name, found[first].size), ('Qwen4-35B', 4))

    def test_pick_fits_the_graphics_card(self):
        models = [qe.Model(str(gb), str(gb), '', size=gb * qe.GIB, path='x') for gb in (1, 3, 6, 18)]
        self.assertEqual(qe.pick_model(models, vram=8).name, '6')
        self.assertEqual(qe.pick_model(models, vram=0).name, '3')
        self.assertEqual(qe.pick_model(models[3:], vram=8).name, '18')
        self.assertEqual(qe.pick_model(models, saved_key='1', vram=8).name, '1')

    def test_engine_graphics_card_first(self):
        cpu = self.dafin_file('dafin.llama-server.cpu', 'llama', 'cpu', qe.SERVER_EXE)
        gpu = self.dafin_file('dafin.llama-server.vulkan', 'llama', 'vulkan', qe.SERVER_EXE)
        self.dafin('dafin.llama-server.cpu', 'dafin.llama-server.vulkan')
        self.assertEqual(qe.find_engines(self.own), [gpu, cpu])


@unittest.skipIf(qe.WINDOWS, 'the stand-in server is a script')
class Running(Case):
    def setUp(self):
        super().setUp()
        self.engines = []
        for kind in ('vulkan', 'cpu'):
            exe = self.dafin_file('dafin.llama-server.' + kind, 'llama', kind, qe.SERVER_EXE)
            with open(exe, 'w') as f:
                f.write(FAKE_SERVER)
            self.engines.append(exe)
        self.dafin_file('dafin.llm.qwen35-4b', 'Qwen3.5-4B.gguf')
        self.dafin('dafin.llama-server.cpu', 'dafin.llama-server.vulkan', 'dafin.llm.qwen35-4b')
        self.model = qe.find_models(self.own)[0]
        self.runner = qe.Runner(self.own)
        self.addCleanup(self.runner.stop)

    def test_starts_answers_and_stops(self):
        self.runner.ensure(self.model)
        process = self.runner._process
        self.assertEqual(self.runner.chat([])['content'], 'hello')
        self.runner.ensure(self.model)
        self.assertIs(self.runner._process, process)
        self.runner.stop()
        self.assertIsNotNone(process.poll())
        self.assertRaises(qe.Cancelled, self.runner._check_stopping)

    def test_falls_back_to_the_processor(self):
        open(self.engines[0] + '.broken', 'w').close()
        self.runner.ensure(self.model)
        self.assertEqual(self.runner._process.args[0], self.engines[1])

    def test_says_why_it_did_not_start(self):
        for exe in self.engines:
            open(exe + '.broken', 'w').close()
        with self.assertRaisesRegex(qe.LocalAiError, 'no graphics driver'):
            self.runner.ensure(self.model)


class Downloading(Case):
    def setUp(self):
        super().setUp()
        files = self.files = {}
        self.ranges = ranges = []

        class Handler(http.server.BaseHTTPRequestHandler):
            def do_GET(self):
                data = files.get(self.path)
                if data is None:
                    return self.send_error(404)
                wanted = self.headers.get('Range')
                ranges.append(wanted)
                start = int(wanted[6:-1]) if wanted else 0
                if wanted and start >= len(data):
                    return self.send_error(416)
                self.send_response(206 if wanted else 200)
                self.send_header('Content-Length', str(len(data) - start))
                self.end_headers()
                self.wfile.write(data[start:])

            def log_message(self, *args):
                pass

        server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        self.api = 'http://127.0.0.1:%d' % server.server_port

    def publish_model(self, data, sha=None):
        repo, name = qe.DEFAULT_MODEL_REPO, 'Qwen3.5-4B-Q4_K_M.gguf'
        self.files['/api/models/%s?blobs=true' % repo] = json.dumps({'sha': 'c0', 'siblings': [
            {'rfilename': 'README.md'}, {'rfilename': 'mmproj-F16.gguf', 'lfs': {'sha256': 'no'}},
            {'rfilename': name, 'lfs': {'sha256': sha or hashlib.sha256(data).hexdigest()}}]}).encode()
        self.files['/%s/resolve/c0/%s' % (repo, name)] = data
        return os.path.join(self.own, 'models', name)

    def download(self, cancelled=lambda: False):
        return qe.download_model(self.own, lambda done, total: None, cancelled, api=self.api)

    def test_model_is_then_found(self):
        target = self.publish_model(b'weights' * 1000)
        self.assertEqual(self.download(), target)
        self.assertEqual([m.path for m in qe.find_models(self.own)], [target])

    def test_resumes(self):
        target = self.publish_model(b'0123456789')
        self.write(target + '.part', data=b'0123')
        self.download()
        self.assertEqual(self.ranges[-1], 'bytes=4-')
        with open(target, 'rb') as f:
            self.assertEqual(f.read(), b'0123456789')

    def test_damaged_file_is_not_kept(self):
        target = self.publish_model(b'weights', sha='0' * 64)
        self.assertRaises(qe.LocalAiError, self.download)
        self.assertFalse(os.path.exists(target) or os.path.exists(target + '.part'))

    def test_cancel(self):
        target = self.publish_model(b'weights')
        self.assertRaises(qe.Cancelled, self.download, lambda: True)
        self.assertFalse(os.path.exists(target))

    def test_engine(self):
        bundle = io.BytesIO()
        with zipfile.ZipFile(bundle, 'w') as z:
            z.writestr('build/bin/' + qe.SERVER_EXE, 'program')
        name = 'llama-%s-bin-%s-x64.zip' % (qe.LLAMA_TAG, 'win-cpu' if qe.WINDOWS else 'ubuntu')
        other = 'llama-%s-bin-%s-x64.zip' % (qe.LLAMA_TAG, 'win-vulkan' if qe.WINDOWS else 'ubuntu-vulkan')
        self.files['/f'] = bundle.getvalue()
        self.files['/repos/%s/releases/tags/%s' % (qe.LLAMA_REPO, qe.LLAMA_TAG)] = json.dumps({'assets': [
            {'name': other, 'digest': 'sha256:no', 'browser_download_url': self.api + '/no'},
            {'name': name, 'digest': 'sha256:' + hashlib.sha256(self.files['/f']).hexdigest(),
             'browser_download_url': self.api + '/f'}]}).encode()
        qe.download_engine(self.own, False, lambda done, total: None, lambda: False, api=self.api)
        self.assertEqual(qe.find_engines(self.own),
                         [os.path.join(self.own, 'engine', 'build', 'bin', qe.SERVER_EXE)])


if __name__ == '__main__':
    unittest.main()
