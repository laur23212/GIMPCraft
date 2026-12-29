#!/usr/bin/env python3
#   This program is free software: you can redistribute it and/or modify
#   it under the terms of the GNU General Public License as published by
#   the Free Software Foundation; either version 3 of the License, or
#   (at your option) any later version.
#
#   This program is distributed in the hope that it will be useful,
#   but WITHOUT ANY WARRANTY; without even the implied warranty of
#   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#   GNU General Public License for more details.
#
#   You should have received a copy of the GNU General Public License
#   along with this program.  If not, see <https://www.gnu.org/licenses/>.

"""Finds a Qwen model that is already on this computer and runs it.

No GIMP import here: everything in this file can be tested without GIMP.

Where a model is looked for, best first:
  1. Dafin's add-ons (installed.json, including models put on another drive)
  2. the folder this plug-in downloads to
  3. LM Studio's and Hugging Face's model folders (GGUF files)
  4. a running Ollama or LM Studio server, or an Ollama that can be started
A GGUF file is run with llama.cpp's llama-server, Dafin's copy when there is one.
Nothing is downloaded unless download_model() or download_engine() is called.
"""

import atexit
import contextlib
import ctypes
import glob
import hashlib
import json
import os
import re
import secrets
import shutil
import socket
import subprocess
import sys
import threading
import time
import urllib.error
import urllib.request
import zipfile

WINDOWS = sys.platform == 'win32'
SERVER_EXE = 'llama-server.exe' if WINDOWS else 'llama-server'
GIB = 1024 ** 3

OLLAMA_URL = 'http://127.0.0.1:11434'
LMSTUDIO_URL = 'http://127.0.0.1:1234'

# The llama.cpp release and the default model Dafin uses as well.
LLAMA_REPO = 'ggml-org/llama.cpp'
LLAMA_TAG = 'v1.1.1'
DEFAULT_MODEL_REPO = 'unsloth/Qwen3.5-4B-GGUF'
DEFAULT_MODEL_FILE = r'(^|/)[^/]*-Q4_K_M\.gguf$'
DEFAULT_MODEL_NAME = 'Qwen3.5 4B'
DEFAULT_MODEL_GB = 2.7

# "qwen" models that cannot hold a conversation.
NOT_CHAT = re.compile(r'embed|rerank|image|audio|tts|asr|guard|mmproj', re.I)

CONTEXT_TOKENS = 8192
IDLE_STOP_SECONDS = 600
START_TIMEOUT_SECONDS = 240


class LocalAiError(Exception):
    """A problem with a message that can be shown to the person."""


class Cancelled(Exception):
    pass


def is_qwen_chat(name):
    return 'qwen' in name.lower() and not NOT_CHAT.search(name)


# ---- Finding models ---------------------------------------------------------

class Model:
    """kind "gguf": path is a file for llama-server. kind "server": base_url + served_name."""

    def __init__(self, key, name, source, size=0, path=None, mmproj=None,
                 base_url=None, served_name=None, preferred=False, start=None):
        self.key = key
        self.name = name
        self.source = source
        self.size = size
        self.path = path
        self.mmproj = mmproj
        self.base_url = base_url
        self.served_name = served_name
        self.preferred = preferred
        self.start = start        # command that starts the server, when it is not running

    @property
    def kind(self):
        return 'gguf' if self.path else 'server'

    @property
    def label(self):
        size = ', %.1f GB' % (self.size / GIB) if self.size else ''
        return '%s (%s%s)' % (self.name, self.source, size)


def dafin_data_dir():
    """QStandardPaths::AppDataLocation for organization "Dafin", application "Dafin"."""
    if WINDOWS:
        base = os.environ.get('APPDATA', '')
    else:
        base = os.environ.get('XDG_DATA_HOME') or os.path.expanduser('~/.local/share')
    return os.path.join(base, 'Dafin', 'Dafin') if base else ''


def dafin_active_model():
    """The model picked in Dafin (QSettings "localAi/model"), or ''."""
    if WINDOWS:
        try:
            import winreg
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r'Software\Dafin\Dafin\localAi') as key:
                return str(winreg.QueryValueEx(key, 'model')[0])
        except OSError:
            return ''
    base = os.environ.get('XDG_CONFIG_HOME') or os.path.expanduser('~/.config')
    section = ''
    try:
        with open(os.path.join(base, 'Dafin', 'Dafin.conf'), encoding='utf-8') as conf:
            for line in conf:
                line = line.strip()
                if line.startswith('['):
                    section = line
                elif section == '[localAi]' and line.startswith('model='):
                    return line[len('model='):].strip('"')
    except (OSError, UnicodeDecodeError):
        pass
    return ''


def dafin_addons():
    """[(id, folder)] of the add-ons Dafin has recorded and whose folder is there."""
    addons_dir = os.path.join(dafin_data_dir(), 'addons')
    try:
        with open(os.path.join(addons_dir, 'installed.json'), encoding='utf-8') as f:
            entries = json.load(f).get('addons', [])
    except (OSError, ValueError, AttributeError):
        return []
    found = []
    for entry in entries if isinstance(entries, list) else []:
        if not isinstance(entry, dict) or not isinstance(entry.get('id'), str):
            continue
        folder = entry.get('dir') or os.path.join(addons_dir, entry['id'])
        if isinstance(folder, str) and os.path.isdir(folder):
            found.append((entry['id'], os.path.normpath(folder)))
    return found


def gguf_files(folder):
    """[(model file, mmproj file or None)]; a split model is listed once, by its first part."""
    found = []
    for root, _dirs, files in os.walk(folder):
        ggufs = sorted(f for f in files if f.lower().endswith('.gguf'))
        mmproj = next((f for f in ggufs if 'mmproj' in f.lower()), None)
        for name in ggufs:
            part = re.search(r'-(\d{5})-of-\d{5}\.gguf$', name, re.I)
            if 'mmproj' in name.lower() or (part and part.group(1) != '00001'):
                continue
            found.append((os.path.join(root, name),
                          os.path.join(root, mmproj) if mmproj else None))
    return found


def _gguf_size(path):
    """Size of a model file, with every part of a split one."""
    match = re.search(r'-00001(-of-\d{5}\.gguf)$', path, re.I)
    if not match:
        return os.path.getsize(path)
    folder, prefix = os.path.split(path[:match.start()])
    return sum(os.path.getsize(os.path.join(folder, f)) for f in os.listdir(folder)
               if f.startswith(prefix) and f.endswith(match.group(1)))


def _gguf_model(path, mmproj, source, **more):
    name = os.path.basename(path)[:-len('.gguf')]
    return Model('file:' + path, re.sub(r'-00001-of-\d{5}$', '', name), source,
                 size=_gguf_size(path), path=path, mmproj=mmproj, **more)


def model_folders(own_dir):
    home = os.path.expanduser('~')
    hf_home = os.environ.get('HF_HOME') or os.path.join(home, '.cache', 'huggingface')
    return [
        ('GIMPCraft', os.path.join(own_dir, 'models')),
        ('LM Studio', os.path.join(home, '.lmstudio', 'models')),
        ('LM Studio', os.path.join(home, '.cache', 'lm-studio', 'models')),
        ('Hugging Face', os.environ.get('HF_HUB_CACHE') or os.path.join(hf_home, 'hub')),
    ]


def get_json(url, timeout=2.5, headers=None):
    request = urllib.request.Request(url, headers=headers or {})
    with _opener(url).open(request, timeout=timeout) as reply:
        return json.load(reply)


def _opener(url):
    # A system proxy must never see, or break, requests to this computer.
    if url.startswith('http://127.0.0.1:'):
        return urllib.request.build_opener(urllib.request.ProxyHandler({}))
    return urllib.request.build_opener()


def _ollama_on_disk():
    """Names of the models an Ollama that is not running has, from its manifests folder."""
    root = os.environ.get('OLLAMA_MODELS') or os.path.join(os.path.expanduser('~'), '.ollama', 'models')
    library = os.path.join(root, 'manifests', 'registry.ollama.ai', 'library')
    names = []
    try:
        for name in sorted(os.listdir(library)):
            for tag in sorted(os.listdir(os.path.join(library, name))):
                with open(os.path.join(library, name, tag), encoding='utf-8') as f:
                    size = sum(layer.get('size', 0) for layer in json.load(f).get('layers', []))
                names.append(('%s:%s' % (name, tag), size))
    except (OSError, ValueError, AttributeError):
        pass
    return names


def _ollama_exe():
    exe = shutil.which('ollama')
    if not exe and WINDOWS:
        exe = os.path.join(os.environ.get('LOCALAPPDATA', ''), 'Programs', 'Ollama', 'ollama.exe')
    return exe if exe and os.path.isfile(exe) else None


def server_models():
    models = []
    start = None
    try:
        tags = [(m.get('name', ''), m.get('size', 0))
                for m in get_json(OLLAMA_URL + '/api/tags').get('models') or []]
    except (OSError, ValueError, AttributeError):
        exe = _ollama_exe()
        tags = _ollama_on_disk() if exe else []
        start = [exe, 'serve'] if exe else None
    for name, size in tags:
        if is_qwen_chat(name):
            models.append(Model('ollama:' + name, name, 'Ollama', size=size, start=start,
                                base_url=OLLAMA_URL + '/v1', served_name=name))
    try:
        for m in get_json(LMSTUDIO_URL + '/v1/models').get('data') or []:
            if is_qwen_chat(m.get('id', '')):
                models.append(Model('lmstudio:' + m['id'], m['id'], 'LM Studio',
                                    base_url=LMSTUDIO_URL + '/v1', served_name=m['id']))
    except (OSError, ValueError, AttributeError):
        pass
    return models


def find_models(own_dir):
    """Every Qwen chat model on this computer. Never downloads anything."""
    models = []
    seen = set()

    def add(path, mmproj, source, **more):
        real = os.path.realpath(path)
        if real not in seen and os.path.isfile(real):
            seen.add(real)
            models.append(_gguf_model(path, mmproj, source, **more))

    active = dafin_active_model()
    for addon_id, folder in dafin_addons():
        if addon_id.startswith('dafin.llm.'):
            for path, mmproj in gguf_files(folder):
                add(path, mmproj, 'Dafin', preferred=addon_id == active)
    for source, folder in model_folders(own_dir):
        for path, mmproj in gguf_files(folder):
            if is_qwen_chat(os.path.basename(path)):
                add(path, mmproj, source)
    return models + server_models()


# Integrated graphics borrow the memory of the computer and only have a little to begin with.
SMALLEST_CARD_GB = 1.9


def vram_gb():
    """Memory of the largest dedicated graphics card in GB, 0 when there is none or it is not known."""
    try:
        out = subprocess.run(['nvidia-smi', '--query-gpu=memory.total', '--format=csv,noheader,nounits'],
                             capture_output=True, text=True, timeout=5, **_no_window()).stdout
        return max(float(line) for line in out.split()) / 1024
    except (OSError, ValueError, subprocess.SubprocessError):
        pass
    best = 0
    if WINDOWS:
        import winreg
        cards = r'SYSTEM\CurrentControlSet\Control\Class\{4d36e968-e325-11ce-bfc1-08002be10318}'
        for i in range(8):
            try:
                with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, '%s\\%04d' % (cards, i)) as key:
                    best = max(best, winreg.QueryValueEx(key, 'HardwareInformation.qwMemorySize')[0])
            except (OSError, TypeError):
                continue
    else:
        for path in glob.glob('/sys/class/drm/card*/device/mem_info_vram_total'):       # AMD
            try:
                with open(path, encoding='ascii') as f:
                    best = max(best, int(f.read()))
            except (OSError, ValueError):
                continue
    return best / GIB if best / GIB >= SMALLEST_CARD_GB else 0


def ram_gb():
    """Memory of this computer in GB, 0 when it is not known."""
    try:
        if not WINDOWS:
            return os.sysconf('SC_PAGE_SIZE') * os.sysconf('SC_PHYS_PAGES') / GIB

        class Status(ctypes.Structure):
            _fields_ = [('length', ctypes.c_ulong), ('load', ctypes.c_ulong)] + [
                (name, ctypes.c_ulonglong) for name in ('total', 'free', 'page', 'page_free', 'virtual',
                                                        'virtual_free', 'extended')]
        status = Status()
        status.length = ctypes.sizeof(status)
        return status.total / GIB if ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status)) else 0
    except (AttributeError, OSError, ValueError):
        return 0


def pick_model(models, saved_key='', vram=0):
    """The saved choice, then the model picked in Dafin, then the largest that fits."""
    for model in models:
        if model.key == saved_key:
            return model
    for model in models:
        if model.preferred:
            return model
    # The conversation and the desktop need room beside the weights.
    limit = (vram - 1.5 if vram >= 4 else 3.5) * GIB
    fitting = [m for m in models if m.size and m.size <= limit]
    if fitting:
        return max(fitting, key=lambda m: m.size)
    return min(models, key=lambda m: m.size or float('inf'), default=None)


# ---- Finding llama-server ---------------------------------------------------

def find_engines(own_dir):
    """llama-server programs, best first: graphics card, then processor."""
    folders = dict(dafin_addons())
    roots = [folders.get('dafin.llama-server.vulkan'), os.path.join(own_dir, 'engine'),
             folders.get('dafin.llama-server.cpu')]
    roots += [folder for addon_id, folder in folders.items() if 'llama' in addon_id]
    engines = []
    for root in roots:
        for folder, _dirs, files in os.walk(root) if root else ():
            exe = os.path.join(folder, SERVER_EXE)
            if SERVER_EXE in files and exe not in engines:
                engines.append(exe)
    on_path = shutil.which('llama-server')
    if on_path and on_path not in engines:
        engines.append(on_path)
    return engines


# ---- Running ----------------------------------------------------------------

def _no_window():
    if not WINDOWS:
        return {}
    return {'creationflags': subprocess.CREATE_NO_WINDOW | subprocess.BELOW_NORMAL_PRIORITY_CLASS}


def library_env(folder):
    """Linux: the environment for a program with libraries in folder.

    The AppImage makes every program use its own libraries. The drivers of AMD and Intel graphics, which belong
    to this computer, can't be loaded with those, and the program would only use the processor.
    """
    env = dict(os.environ)
    paths = env.pop('LD_LIBRARY_PATH', '').split(os.pathsep)
    package = env.get('APPDIR')
    if package:
        env.pop('LD_PRELOAD', None)
        paths = [path for path in paths if not path.startswith(package)]
    paths = [path for path in [folder] + paths if path]
    if paths:
        env['LD_LIBRARY_PATH'] = os.pathsep.join(paths)
    return env


@contextlib.contextmanager
def awake():
    """Windows: the computer does not go to sleep meanwhile. On Linux GIMP does that, see gimpairun.c."""
    if not WINDOWS:
        yield
        return
    set_state = ctypes.windll.kernel32.SetThreadExecutionState      # it belongs to this thread
    set_state(0x80000001)                       # ES_CONTINUOUS | ES_SYSTEM_REQUIRED
    try:
        yield
    finally:
        set_state(0x80000000)


def _die_with_us(process):
    """Windows: ends the server when this plug-in ends, even when it is killed.

    The job object closes with our process, and closing it ends what is in it. The handle is
    kept on purpose.
    """
    if not WINDOWS:
        return None
    from ctypes import wintypes

    class BasicLimits(ctypes.Structure):
        _fields_ = [('PerProcessUserTimeLimit', ctypes.c_int64), ('PerJobUserTimeLimit', ctypes.c_int64),
                    ('LimitFlags', wintypes.DWORD), ('MinimumWorkingSetSize', ctypes.c_size_t),
                    ('MaximumWorkingSetSize', ctypes.c_size_t), ('ActiveProcessLimit', wintypes.DWORD),
                    ('Affinity', ctypes.c_size_t), ('PriorityClass', wintypes.DWORD),
                    ('SchedulingClass', wintypes.DWORD)]

    class ExtendedLimits(ctypes.Structure):
        _fields_ = [('Basic', BasicLimits), ('IoInfo', ctypes.c_uint64 * 6),
                    ('ProcessMemoryLimit', ctypes.c_size_t), ('JobMemoryLimit', ctypes.c_size_t),
                    ('PeakProcessMemoryUsed', ctypes.c_size_t), ('PeakJobMemoryUsed', ctypes.c_size_t)]

    kernel32 = ctypes.WinDLL('kernel32', use_last_error=True)
    kernel32.CreateJobObjectW.restype = wintypes.HANDLE
    kernel32.CreateJobObjectW.argtypes = [ctypes.c_void_p, wintypes.LPCWSTR]
    kernel32.SetInformationJobObject.argtypes = [wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD]
    kernel32.AssignProcessToJobObject.argtypes = [wintypes.HANDLE, wintypes.HANDLE]
    job = kernel32.CreateJobObjectW(None, None)
    if not job:
        return None
    limits = ExtendedLimits()
    limits.Basic.LimitFlags = 0x2000            # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
    kernel32.SetInformationJobObject(job, 9, ctypes.byref(limits), ctypes.sizeof(limits))
    kernel32.AssignProcessToJobObject(job, int(process._handle))
    return job


def _set_pdeathsig():
    """Linux: the same, through the kernel. Follows the *thread* that started the server."""
    try:
        ctypes.CDLL(None).prctl(1, 15)          # PR_SET_PDEATHSIG, SIGTERM
    except (OSError, AttributeError):
        pass


class Runner:
    """Starts a model when it is first needed and stops it after ten idle minutes."""

    def __init__(self, own_dir):
        self.own_dir = own_dir
        self.use_vision = False     # only worth it on a graphics card: one picture takes minutes without
        self.model = None
        self.base_url = None
        self.api_key = None
        self.log_path = os.path.join(own_dir, 'llama-server.log')
        self._vision = False
        self._process = None
        self._job = None
        self._lock = threading.Lock()
        self._stopping = False
        self._idle = None
        atexit.register(self.stop)

    @property
    def can_see(self):
        return bool(self.model and self._vision)

    def ensure(self, model, status=lambda text: None):
        """Call from a thread that lives as long as the program (see _set_pdeathsig)."""
        self._stopping = False
        self._cancel_idle()
        running = self._process is None or self._process.poll() is None
        if self.model is model and self.base_url and running:
            return
        self.stop()
        self._stopping = False
        if model.kind == 'server':
            self._ensure_server(model, status)
            self.base_url, self.api_key, self._vision = model.base_url, None, False
        else:
            self._launch_gguf(model, status)
        self.model = model

    def _ensure_server(self, model, status):
        if not model.start:
            return
        status('starting')
        self._spawn(model.start, None)
        deadline = time.monotonic() + 30
        while time.monotonic() < deadline:
            try:
                get_json(OLLAMA_URL + '/api/tags')
                return
            except (OSError, ValueError):
                self._check_stopping()
                time.sleep(0.5)
        self.stop()
        raise LocalAiError('Ollama did not start.')

    def _launch_gguf(self, model, status):
        engines = find_engines(self.own_dir)
        if not engines:
            raise LocalAiError('The program that runs the model (llama.cpp) is not installed.')
        error = ''
        for exe in engines:
            for mmproj in ([model.mmproj, None] if model.mmproj and self.use_vision else [None]):
                status('loading')
                error = self._try_engine(exe, model, mmproj)
                if error is None:
                    self._vision = bool(mmproj)
                    return
        raise LocalAiError('The model did not start. %s' % error)

    def _try_engine(self, exe, model, mmproj):
        with socket.socket() as probe:
            probe.bind(('127.0.0.1', 0))
            port = probe.getsockname()[1]
        self.api_key = secrets.token_hex(16)
        args = [exe, '-m', model.path, '--host', '127.0.0.1', '--port', str(port),
                '-c', str(CONTEXT_TOKENS), '-np', '1', '-t', str(max(2, (os.cpu_count() or 4) // 2 - 1)),
                '--jinja', '--alias', 'gimpcraft-local']
        if mmproj:
            args += ['--mmproj', mmproj]
        self._spawn(args, os.path.dirname(exe))
        url = 'http://127.0.0.1:%d' % port
        deadline = time.monotonic() + START_TIMEOUT_SECONDS
        while self._process and self._process.poll() is None:
            try:
                get_json(url + '/health', timeout=2)
                self.base_url = url + '/v1'
                return None
            except (OSError, ValueError):
                pass
            if time.monotonic() > deadline:
                self.stop()
                return 'It took too long to load.'
            time.sleep(0.3)
        self._check_stopping()
        self._process = None
        return self._last_log_line()

    def _spawn(self, args, folder):
        os.makedirs(self.own_dir, exist_ok=True)
        env = dict(os.environ) if WINDOWS or not folder else library_env(folder)
        if self.api_key:
            env['LLAMA_API_KEY'] = self.api_key         # not on the command line, where others can read it
        more = _no_window()
        if not WINDOWS:
            more['preexec_fn'] = _set_pdeathsig
            if folder:
                if not os.access(args[0], os.X_OK):
                    os.chmod(args[0], 0o755)
        with self._lock:
            self._check_stopping()
            with open(self.log_path, 'wb') as log:
                self._process = subprocess.Popen(args, cwd=folder, env=env, stdin=subprocess.DEVNULL,
                                                 stdout=log, stderr=subprocess.STDOUT, **more)
            self._job = _die_with_us(self._process)

    def _last_log_line(self):
        try:
            with open(self.log_path, encoding='utf-8', errors='replace') as log:
                lines = [line.strip() for line in log if line.strip()]
            return lines[-1][:300] if lines else ''
        except OSError:
            return ''

    def _check_stopping(self):
        if self._stopping:
            raise Cancelled()

    def _cancel_idle(self):
        if self._idle:
            self._idle.cancel()
            self._idle = None

    def idle(self):
        """Call when a request is done: starts the countdown to stop()."""
        self._cancel_idle()
        self._idle = threading.Timer(IDLE_STOP_SECONDS, self.stop)
        self._idle.daemon = True
        self._idle.start()

    def stop(self):
        """Safe from any thread; also ends a start or a request that is under way."""
        self._stopping = True
        self._cancel_idle()
        with self._lock:
            process, self._process = self._process, None
            self.base_url = self.model = None
        if process and process.poll() is None:
            process.terminate()
            try:
                process.wait(1)                 # it has nothing to save
            except subprocess.TimeoutExpired:
                process.kill()

    def chat(self, messages, tools=None, schema=None, temperature=0.2):
        """One request. Returns the assistant message: {"content": ..., "tool_calls": [...]}.

        With a JSON schema, the content is JSON that follows it.
        """
        body = {'model': self.model.served_name or 'gimpcraft-local', 'messages': messages,
                'temperature': temperature, 'max_tokens': 1500, 'stream': False,
                'chat_template_kwargs': {'enable_thinking': False}}
        if self.model.source == 'Ollama':
            body['reasoning_effort'] = 'none'
        if tools:
            body['tools'] = tools
        if schema:
            body['response_format'] = {'type': 'json_schema',
                                       'json_schema': {'name': 'answer', 'strict': True, 'schema': schema}}
        headers = {'Content-Type': 'application/json'}
        if self.api_key:
            headers['Authorization'] = 'Bearer ' + self.api_key
        request = urllib.request.Request(self.base_url + '/chat/completions',
                                         data=json.dumps(body).encode(), headers=headers)
        try:
            with _opener(self.base_url).open(request, timeout=600) as reply:
                message = json.load(reply)['choices'][0]['message']
        except urllib.error.HTTPError as error:
            self._check_stopping()
            raise LocalAiError('The model answered with an error: %s'
                               % error.read(400).decode('utf-8', 'replace')) from error
        except (OSError, ValueError, KeyError, IndexError) as error:
            self._check_stopping()
            raise LocalAiError('The model stopped answering: %s' % error) from error
        message['content'] = re.sub(r'<think>.*?</think>', '', message.get('content') or '',
                                    flags=re.S).strip()
        return message


# ---- Downloading, only when the person asks ---------------------------------

def _download(url, target, sha256, progress, cancelled):
    """To target + ".part", checked against sha256, then renamed. An interrupted one resumes."""
    os.makedirs(os.path.dirname(target), exist_ok=True)
    part = target + '.part'
    digest = hashlib.sha256()
    done = 0
    if os.path.exists(part):
        with open(part, 'rb') as f:
            while block := f.read(1 << 20):
                digest.update(block)
                done += len(block)
    request = urllib.request.Request(url, headers={'User-Agent': 'GIMPCraft'})
    if done:
        request.add_header('Range', 'bytes=%d-' % done)
    try:
        reply = _opener(url).open(request, timeout=60)
    except urllib.error.HTTPError as error:
        if error.code != 416:
            raise
        reply = None                            # the part file is already complete
    if reply:
        with reply:
            if reply.status != 206:
                digest, done = hashlib.sha256(), 0
            total = done + int(reply.headers.get('Content-Length') or 0)
            with open(part, 'ab' if done else 'wb') as out:
                while block := reply.read(1 << 20):
                    if cancelled():
                        raise Cancelled()
                    out.write(block)
                    digest.update(block)
                    done += len(block)
                    progress(done, total)
    if digest.hexdigest() != sha256:
        os.remove(part)
        raise LocalAiError('The downloaded file is damaged. Please try again.')
    os.replace(part, target)


def download_file(folder, repo, pattern, progress, cancelled, api='https://huggingface.co', save_as=None):
    """The file of a Hugging Face model whose name matches, checked against the SHA-256 published for it."""
    info = get_json('%s/api/models/%s?blobs=true' % (api, repo), timeout=30)
    for file in info.get('siblings', []):
        name, sha = file.get('rfilename', ''), (file.get('lfs') or {}).get('sha256')
        if re.search(pattern, name) and sha:
            target = os.path.join(folder, save_as or os.path.basename(name))
            _download('%s/%s/resolve/%s/%s' % (api, repo, info['sha'], name), target, sha, progress, cancelled)
            return target
    raise LocalAiError('The model was not found on Hugging Face.')


def download_model(own_dir, progress, cancelled, api='https://huggingface.co'):
    """The default Qwen model."""
    return download_file(os.path.join(own_dir, 'models'), DEFAULT_MODEL_REPO, DEFAULT_MODEL_FILE,
                         progress, cancelled, api)


def engine_asset_pattern(gpu):
    if WINDOWS:
        return r'^llama-.+-bin-win-%s-x64\.zip$' % ('vulkan' if gpu else 'cpu')
    return r'^llama-.+-bin-ubuntu-%sx64\.(tar\.gz|zip)$' % ('vulkan-' if gpu else '')


def download_release(target, repo, tag, pattern, progress, cancelled, api='https://api.github.com'):
    """Unpacks the file of a GitHub release whose name matches, checked against the SHA-256 GitHub publishes."""
    release = get_json('%s/repos/%s/releases/tags/%s' % (api, repo, tag), timeout=30,
                       headers={'User-Agent': 'GIMPCraft'})
    for asset in release.get('assets', []):
        digest = asset.get('digest') or ''
        if re.search(pattern, asset.get('name', '')) and digest.startswith('sha256:'):
            break
    else:
        raise LocalAiError('%s has no build for this computer.' % repo.split('/')[1])
    archive = os.path.join(os.path.dirname(target), asset['name'])
    _download(asset['browser_download_url'], archive, digest[len('sha256:'):], progress, cancelled)
    shutil.rmtree(target, ignore_errors=True)
    if archive.endswith('.zip'):
        with zipfile.ZipFile(archive) as bundle:
            bundle.extractall(target)           # refuses paths that leave the folder
    else:
        import tarfile
        with tarfile.open(archive) as bundle:
            bundle.extractall(target, filter='data')
    os.remove(archive)


def download_engine(own_dir, gpu, progress, cancelled, api='https://api.github.com'):
    """llama.cpp's own release build."""
    download_release(os.path.join(own_dir, 'engine'), LLAMA_REPO, LLAMA_TAG, engine_asset_pattern(gpu),
                     progress, cancelled, api)
