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

"""Runs the image models behind AI Fill and AI Reimagine, on this computer. Does not use GIMP.

The person picks one of MODELS. All of them are run by one program, stable-diffusion.cpp's sd-cli, so
there is no Python environment or server to set up. Files that are already on this computer are used
where they are. Nothing is downloaded unless download_missing() is called.
"""

import collections
import glob
import json
import math
import os
import re
import shutil
import struct
import subprocess
import threading
import zlib

import qwen_engine as qe
from qwen_engine import Cancelled, LocalAiError

SD_EXE = 'sd-cli.exe' if qe.WINDOWS else 'sd-cli'
SD_REPO = 'leejet/stable-diffusion.cpp'
SD_TAG = 'master-920-2f88688'

def N_(message): return message


# What the models run on. kind: "card" is a dedicated graphics card, "integrated" the graphics of the processor and
# "processor" the processor itself. The last two do the same, but take many times as long.
# name: for sd-cli, empty if it chooses itself.
Computer = collections.namedtuple('Computer', 'kind name')
SLOW_AREA = 768 * 768       # pixels to work on without a card; the time grows with them
SLOW_FILE = 'slow'          # in own_dir, only there without a card. gimpairun.c looks for it

# file: (pattern of a usable file, Hugging Face repository, file to download, GB, name to save it as)
PARTS = {
    'flux': (r'flux-?2-klein-4b[^/\\]*\.(gguf|safetensors)$', 'leejet/FLUX.2-klein-4B-GGUF',
             r'-Q8_0\.gguf$', 4.3, None),
    'qwen': (r'qwen_?3-4b(?!.*(embed|rerank|vl|guard))[^/\\]*\.(gguf|safetensors)$', 'unsloth/Qwen3-4B-GGUF',
             r'^Qwen3-4B-Q4_K_M\.gguf$', 2.5, None),
    'flux-vae': (r'flux2[-_](vae|ae)\.safetensors$', 'Comfy-Org/flux2-klein-4B',
                 r'vae/flux2-vae\.safetensors$', 0.34, None),
}
# The parts of a Stable Diffusion model have the same names in every repository.
for _key, _repo, _path, _size in (
        ('sdxl-unet', 'diffusers/stable-diffusion-xl-1.0-inpainting-0.1',
         'unet/diffusion_pytorch_model.fp16', 5.14),
        ('sdxl-clip-l', 'diffusers/stable-diffusion-xl-1.0-inpainting-0.1', 'text_encoder/model.fp16', 0.25),
        ('sdxl-clip-g', 'diffusers/stable-diffusion-xl-1.0-inpainting-0.1', 'text_encoder_2/model.fp16', 1.39),
        ('sdxl-vae', 'madebyollin/sdxl-vae-fp16-fix', 'sdxl_vae', 0.33),
        ('dreamshaper-unet', 'Lykon/dreamshaper-8-inpainting', 'unet/diffusion_pytorch_model.fp16', 1.72),
        ('dreamshaper-clip', 'Lykon/dreamshaper-8-inpainting', 'text_encoder/model.fp16', 0.25),
        ('dreamshaper-vae', 'Lykon/dreamshaper-8-inpainting', 'vae/diffusion_pytorch_model.fp16', 0.17)):
    _name = 'fill-%s.safetensors' % _key
    PARTS[_key] = ('^%s$' % re.escape(_name), _repo, '^%s$' % re.escape(_path + '.safetensors'), _size, _name)
ENGINE_GB = 0.03

SD_NEGATIVE = ['-n', 'text, watermark, frame, blurry, deformed, low quality']

# files: {sd-cli option: PARTS key}. edits: also give the model the picture as it is, to work from.
# area: pixels it works on; more is slower and needs more memory. empty: the prompt that removes.
# amounts: how much AI Reimagine changes, see Amount.
Model = collections.namedtuple('Model', 'title about files edits area steps options empty amounts')

# start: begin from the picture with noise on it, instead of only from noise. steps: how many are really
# done, for the progress. options: more noise at the start keeps less of the picture.
Amount = collections.namedtuple('Amount', 'start steps options')

# FLUX sees the picture anyway. These are its noise levels, from the first step to none.
FLUX_AMOUNTS = {
    'little': Amount(True, 4, ['--steps', '4', '--sigmas', '0.72,0.58,0.42,0.22,0', '--strength', '1']),
    'medium': Amount(True, 4, ['--steps', '4', '--sigmas', '0.9,0.79,0.62,0.37,0', '--strength', '1']),
    'lot': Amount(False, 4, ['--steps', '4']),
}
# The others only have what is left of the picture below the noise. sd-cli does one step more than its share.
SD_AMOUNTS = {
    'little': Amount(True, 11, ['--steps', '25', '--strength', '0.4']),
    'medium': Amount(True, 16, ['--steps', '25', '--strength', '0.6']),
    'lot': Amount(True, 21, ['--steps', '25', '--strength', '0.8']),
}

MODELS = {
    'flux': Model(
        'FLUX.2 klein 4B', N_("Best results. Fast with 8 GB of graphics memory, slow without a graphics card."),
        {'--diffusion-model': 'flux', '--llm': 'qwen', '--vae': 'flux-vae'}, True, 1024 * 1024, 4,
        ['--cfg-scale', '1', '--sampling-method', 'euler'],
        'Remove whatever is in the marked area, a person or a thing, together with its shadow. Nothing and '
        'nobody stands there afterwards. Show what was behind it: continue the walls, floor, furniture and '
        'patterns around it, with the same light, perspective, sharpness and grain.', FLUX_AMOUNTS),
    'sdxl': Model(
        'SDXL Inpainting', N_("An older model made for filling. Best with 8 GB of graphics memory."),
        {'--diffusion-model': 'sdxl-unet', '--clip_l': 'sdxl-clip-l', '--clip_g': 'sdxl-clip-g',
         '--vae': 'sdxl-vae'}, False, 1024 * 1024, 25,
        ['--cfg-scale', '6', '--sampling-method', 'dpm++2m', '--scheduler', 'karras'] + SD_NEGATIVE,
        'empty background, seamless continuation of the surroundings', SD_AMOUNTS),
    'dreamshaper': Model(
        'DreamShaper 8 Inpainting',
        N_("The smallest and fastest, but it draws worse. Enough for 4 GB of graphics memory."),
        {'--diffusion-model': 'dreamshaper-unet', '--clip_l': 'dreamshaper-clip', '--vae': 'dreamshaper-vae'},
        False, 640 * 640, 25,
        ['--cfg-scale', '6', '--sampling-method', 'dpm++2m', '--scheduler', 'karras'] + SD_NEGATIVE,
        'empty background, seamless continuation of the surroundings', SD_AMOUNTS),
}

# For AI Fill with words, instead of Model.options. With the negative prompt, or with weaker guidance, this
# model mostly continues the background and what was asked for is missing.
DESCRIBED_OPTIONS = {
    'dreamshaper': ['--cfg-scale', '9', '--sampling-method', 'dpm++2m', '--scheduler', 'karras'],
}

# What AI Reimagine can make of a layer: (title, for a model that edits, for one that only knows descriptions).
# The keys and their order are the same in app/display/gimpreimaginebox.c.
STYLES = {
    'fresh': (N_("Fresh version"), 'as a more beautiful photo with better light and richer detail',
              'beautiful photo, perfect light, rich detail'),
    'sunset': (N_("Sunset"), 'as a photo at sunset, with warm golden light and long shadows',
               'photo at sunset, warm golden light, long shadows'),
    'night': (N_("Night"), 'as a photo at night, with a dark sky and glowing lights',
              'photo at night, dark sky, glowing lights'),
    'winter': (N_("Winter"), 'as a photo in winter, with snow on everything', 'photo in winter, snow everywhere'),
    'watercolor': (N_("Watercolor"), 'as a watercolor painting with soft washes on textured paper',
                   'watercolor painting, soft washes, textured paper'),
    'oil': (N_("Oil painting"), 'as an oil painting with thick visible brush strokes',
            'oil painting, thick brush strokes, canvas'),
    'pencil': (N_("Pencil"), 'as a detailed pencil drawing on white paper',
               'detailed pencil drawing, graphite on white paper'),
    'anime': (N_("Anime"), 'as a frame of an anime film, with clean lines and painted backgrounds',
              'anime style, clean lines, painted background'),
    'comic': (N_("Comic"), 'as a comic book panel with bold ink outlines and flat colors',
              'comic book panel, bold ink outlines, flat colors'),
    '3d': (N_("3D film"), 'as a frame of a 3D animated film, with soft light and rounded shapes',
           '3D animated film, soft light, rounded shapes'),
    'clay': (N_("Clay"), 'as a scene made of modeling clay, photographed in a studio',
             'scene made of modeling clay, stop motion, studio light'),
    'neon': (N_("Neon city"), 'as a futuristic scene lit by neon signs, with reflections on wet ground',
             'futuristic, neon lights, reflections on wet ground'),
}

# Makes someone smile, for AI Smile: {who: {how much: what to ask for}}. FLUX sees the face and draws the cheeks and the
# eyes with it, which is what makes a smile real.
# Only name what everybody has: "keep the glasses" puts glasses on people who have none.
_PERSON = (' The cheeks lift and the eyes smile a little. Keep the same person, face, hair, skin, head position, light, '
           'background and sharpness exactly as they are.')
_ANIMAL = (' with one neat row of perfect, even white human teeth like in a toothpaste advertisement, no fangs. Realistic '
           'photo, hilarious and friendly. Keep the same animal, fur, eyes, nose, head position, light and background '
           'exactly as they are.')
# "below its nostrils": without it, a horse got a second mouth across its nose.
SMILES = {
    'person': {'small': 'Make this person smile gently and naturally, with the lips a little open so that the upper teeth '
                        'show a bit.' + _PERSON,
               'big': 'Make this person smile happily with a warm, natural smile that shows the upper teeth.' + _PERSON},
    'animal': {'small': 'Give this animal a small, smug smile in its own mouth, right below its nostrils,' + _ANIMAL,
               'big': 'Give this animal a big funny smile in its own mouth, right below its nostrils,' + _ANIMAL},
}

# Models that work on more pixels than this need much graphics memory.
SMALL_AREA = 640 * 640
MIN_CROP = 512
MIN_SIDE = 256
MAX_SIDE = 2048
MAX_UPSCALE = 2.0


# ---- Geometry ---------------------------------------------------------------

def crop_for(bounds, width, height, area):
    """The part of the image the model sees: the selection and enough around it to match.

    Returns (x, y, crop width, crop height, model width, model height).
    """
    x1, y1, x2, y2 = bounds
    margin = max(64, round(0.5 * max(x2 - x1, y2 - y1)))

    def span(low, high, limit):
        size = min(limit, max(high - low + 2 * margin, MIN_CROP))
        start = min(max(0, (low + high - size) // 2), limit - size)
        return start, size

    x, w = span(x1, x2, width)
    y, h = span(y1, y2, height)
    scale = min(MAX_UPSCALE, math.sqrt(area / (w * h)))
    return x, y, w, h, max(64, round(w * scale / 16) * 16), max(64, round(h * scale / 16) * 16)


def face_crop(face, width, height, slow=False):
    """The same as crop_for(), for a face at (x, y, width, height): a square around it, if there is room."""
    x, y, w, h = face
    size = 1.75 * max(w, h)
    crop_width, crop_height = max(16, min(width, round(size))), max(16, min(height, round(size)))
    left = min(max(0, round(x + w / 2 - crop_width / 2)), width - crop_width)
    top = min(max(0, round(y + h / 2 - crop_height / 2)), height - crop_height)
    # Below 512 it draws faces badly. More than what is in the photo only takes longer.
    side = min(max(512, math.sqrt(crop_width * crop_height)), 512 if slow else 768)
    scale = side / math.sqrt(crop_width * crop_height)
    return (left, top, crop_width, crop_height) + tuple(
        max(MIN_SIDE, min(MAX_SIDE, round(length * scale / 16) * 16)) for length in (crop_width, crop_height))


def whole_size(width, height, area):
    """The size to draw a whole layer at. Very long ones get another shape, and get theirs back afterwards."""
    scale = math.sqrt(area / (width * height))
    return tuple(max(MIN_SIDE, min(MAX_SIDE, round(side * scale / 16) * 16)) for side in (width, height))


ORDERS = re.compile(r'\b(replace|remove|change|turn|make|add|put|place|insert|draw|paint|color|colour|give|erase|'
                    r'delete|show|extend|open|close|move|fix|restore)\b', re.I)


# Each one needs graphics memory and time of its own.
MAX_REFERENCES = 2


_computer = {}              # {path of the engine: Computer}


def read_devices(text):
    """The Computer, from what sd-cli --list-devices prints."""
    shared = {'vulkan' + number for number in re.findall(r'^ggml_vulkan: (\d+) = .*\| uma: 1\b', text, re.M)}
    names = [name for name in re.findall(r'^(\w+)\t', text, re.M) if not name.upper().startswith('CPU')]
    cards = [name for name in names if name.lower() not in shared]
    if cards:
        # With integrated graphics beside it, sd-cli would take whatever is first.
        return Computer('card', cards[0] if len(cards) < len(names) else '')
    return Computer('integrated', names[0]) if names else Computer('processor', 'cpu')


def computer(own_dir):
    """The Computer. Only the engine really knows; without it, whether there is a card is a guess."""
    engine = find_engine(own_dir)
    if not engine:
        return Computer('card' if qe.vram_gb() else 'integrated', '')
    if engine not in _computer:
        more = qe._no_window()
        if not qe.WINDOWS:
            more['env'] = qe.library_env(os.path.dirname(engine))
        try:
            if not qe.WINDOWS and not os.access(engine, os.X_OK):
                os.chmod(engine, 0o755)
            text = subprocess.run([engine, '--list-devices'], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                  stderr=subprocess.STDOUT, timeout=60, **more).stdout.decode('utf-8', 'replace')
        except (OSError, subprocess.SubprocessError):
            text = ''
        # An engine that can't tell is an older one, or somebody's own. It chooses itself, as it always has.
        _computer[engine] = (read_devices(text) if re.search(r'^CPU\w*\t', text, re.M) else
                             Computer('card' if qe.vram_gb() else 'processor', ''))
        path = os.path.join(own_dir, SLOW_FILE)
        try:
            if _computer[engine].kind == 'card':
                if os.path.exists(path):
                    os.remove(path)
            else:
                with open(path, 'w', encoding='ascii') as f:
                    f.write(_computer[engine].kind)
        except OSError:
            pass
    return _computer[engine]


def is_slow(own_dir):
    return computer(own_dir).kind != 'card'


def device_options(found):
    """For sd-cli. A list of what to try, one after the other."""
    if found.kind == 'card':
        return [(['--backend', found.name] if found.name else []) + ['--offload-to-cpu']]
    # Graphics and processor share the memory: a copy of the model in it would take it twice.
    on_processor = ['--backend', 'cpu', '--mmap'] if found.name else ['--mmap']
    if found.kind == 'processor':
        return [on_processor]
    return [['--backend', 'te=cpu,vae=cpu,diffusion=%s' % found.name, '--params-backend', 'disk'], on_processor]


def area_for(model, references, slow=False):
    """The pixels to work on. On a small card, reference pictures leave no room for the full size."""
    area = MODELS[model].area
    if slow:
        area = min(area, SLOW_AREA)
    if references and MODELS[model].edits and qe.vram_gb() < 7:
        return min(area, 768 * 768)
    return area


def fill_prompt(model, text, references=0):
    """A model that edits needs to be told what to do, and what to look at. The others need a description."""
    text = text.strip().rstrip('.')
    if references and MODELS[model].edits:
        which = 'picture 2' if references == 1 else 'pictures 2 and 3'
        return ('%s. Take how it looks from %s: the same shapes, colors, materials and details. Put it into '
                'picture 1, with the light and shadows, perspective, sharpness and grain of picture 1. Keep '
                'everything else in picture 1 as it is.' % (
                    (text if ORDERS.search(text) else 'Add %s' % text) if text else
                    'Add what %s shows' % which, which))
    if not text:
        return MODELS[model].empty
    if not MODELS[model].edits:
        return text
    return (text if ORDERS.search(text) else 'Add %s' % text) + (
        '. It must belong to this photo: the same light and shadows, colors, perspective, sharpness and grain as '
        'what surrounds it. Keep everything else as it is.')


def reimagine_prompt(model, style, amount, text):
    """What to ask the model for. text is what the person wrote, style one of STYLES or empty."""
    text = text.strip().rstrip('.')
    _title, edit, tags = STYLES[style] if style else ('', '', '')
    if not MODELS[model].edits:
        return ', '.join(filter(None, [text, tags]))
    if edit:
        ask = 'Redraw this picture %s.' % edit
        if text:
            ask += ' %s.' % text
    else:
        ask = '%s.' % text
    return ask + {'little': ' Keep every person, object, pose and the composition exactly as they are.',
                  'medium': ' Keep the same subjects, poses and composition.',
                  'lot': ' Keep the main subject recognizable, and be free with everything else.'}[amount]


# ---- What is on this computer -----------------------------------------------

def _folders(own_dir):
    home = os.path.expanduser('~')
    local = os.environ.get('LOCALAPPDATA') or ''
    folders = [folder for _source, folder in qe.model_folders(own_dir)]
    folders += [folder for _id, folder in qe.dafin_addons()]
    folders += glob.glob(os.path.join(home, 'ComfyUI*', 'models'))
    folders += glob.glob(os.path.join(home, 'Documents', 'ComfyUI*', 'models'))
    if local:
        folders.append(os.path.join(local, 'Programs', 'ComfyUI', 'models'))
    return folders


def find_parts(own_dir):
    """{PARTS key: path} of the model files that are here."""
    found = {}
    for folder in _folders(own_dir):
        for root, _dirs, files in os.walk(folder):
            for file in sorted(files):
                for name, (pattern, *_rest) in PARTS.items():
                    if name not in found and re.search(pattern, file, re.I):
                        found[name] = os.path.join(root, file)
    return found


def find_engine(own_dir):
    for folder, _dirs, files in os.walk(os.path.join(own_dir, 'fill-engine')):
        if SD_EXE in files:
            return os.path.join(folder, SD_EXE)
    return shutil.which('sd-cli')


def missing(own_dir, model):
    """(what the model still needs: PARTS keys and "engine", GB to download)."""
    here = find_parts(own_dir)
    names = [name for name in MODELS[model].files.values() if name not in here]
    size = sum(PARTS[name][3] for name in names)
    if not find_engine(own_dir):
        names.append('engine')
        size += ENGINE_GB
    return names, size


def pick_model(own_dir):
    """The model used last, then one that is installed, then the best one."""
    try:
        with open(os.path.join(own_dir, 'fill.json'), encoding='utf-8') as f:
            saved = json.load(f).get('model')
    except (OSError, ValueError, AttributeError):
        saved = None
    installed = [key for key in MODELS if not missing(own_dir, key)[0]]
    return saved if saved in installed else (installed or list(MODELS))[0]


def model_for_references(own_dir, model):
    """model if it can look at pictures, else one that can: installed if possible."""
    if MODELS[model].edits:
        return model
    able = [key for key in MODELS if MODELS[key].edits]
    return next((key for key in able if not missing(own_dir, key)[0]), able[0])


def recommend_model(own_dir):
    """For who has none yet: the best one that this graphics card can run."""
    model = pick_model(own_dir)
    return 'dreamshaper' if missing(own_dir, model)[0] and 0 < qe.vram_gb() < 7 else model


def save_choice(own_dir, model):
    with open(os.path.join(own_dir, 'fill.json'), 'w', encoding='utf-8') as f:
        json.dump({'model': model}, f)


def engine_asset_pattern():
    """The one for graphics. It also works on the processor alone, and on integrated graphics."""
    return r'-bin-win-vulkan-x64\.zip$' if qe.WINDOWS else r'-bin-Linux-Ubuntu-[\d.]+-x86_64-vulkan\.zip$'


def download_missing(own_dir, model, progress, cancelled, **api):
    """progress gets one fraction for all the files together."""
    names, total = missing(own_dir, model)
    before = 0
    for name in names:
        size = ENGINE_GB if name == 'engine' else PARTS[name][3]

        def report(done, whole):
            progress((before + size * done / whole) / total if whole else 0)

        if name == 'engine':
            os.makedirs(own_dir, exist_ok=True)
            qe.download_release(os.path.join(own_dir, 'fill-engine'), SD_REPO, SD_TAG,
                                engine_asset_pattern(), report, cancelled, **api)
        else:
            _pattern, repo, file, _size, save_as = PARTS[name]
            qe.download_file(os.path.join(own_dir, 'models'), repo, file, report, cancelled,
                             save_as=save_as, **api)
        before += size


# ---- Running ----------------------------------------------------------------

# Where each part is in a folder laid out as by diffusers.
LAYOUT = {'--diffusion-model': 'unet/diffusion_pytorch_model', '--clip_l': 'text_encoder/model',
          '--clip_g': 'text_encoder_2/model', '--vae': 'vae/diffusion_pytorch_model'}


def model_folder(own_dir, key, parts):
    """The parts of a Stable Diffusion model as one folder, without a second copy of them.

    The parts are in the diffusers format, and sd-cli only finds out which model they are when it
    reads them as such a folder: given one by one, it fails with "get sd version from file failed".
    """
    folder = os.path.join(own_dir, 'folders', key)
    for option, path in parts:
        link = os.path.join(folder, *(LAYOUT[option] + '.safetensors').split('/'))
        os.makedirs(os.path.dirname(link), exist_ok=True)
        if os.path.lexists(link):
            os.remove(link)
        try:
            os.link(path, link)         # also allowed on Windows
        except OSError:                 # another drive
            os.symlink(os.path.abspath(path), link)
    return folder


def write_white_png(path, width, height):
    """A mask that says: all of the picture."""
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))

    rows = (b'\x00' + b'\xff' * width) * height
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 0, 0, 0, 0))
                + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))

def _plain_path(path, folder):
    """A path sd-cli can open. On Windows it cannot open one with letters such as "ț" in it."""
    if not qe.WINDOWS:
        return path
    try:
        relative = os.path.relpath(path, folder)
        if relative.isascii() and not relative.startswith('..'):
            return relative
    except ValueError:                          # another drive
        pass
    if path.isascii():
        return path
    import ctypes
    buffer = ctypes.create_unicode_buffer(1024)
    if ctypes.windll.kernel32.GetShortPathNameW(path, buffer, len(buffer)) and buffer.value.isascii():
        return buffer.value
    raise LocalAiError('The AI cannot open this file because of the letters in its path: %s' % path)


class Filler:
    """One fill at a time. The model is loaded for each one, so it keeps no memory afterwards."""

    def __init__(self, own_dir):
        self.own_dir = own_dir
        self.log_path = os.path.join(own_dir, 'sd-cli.log')
        self._process = None
        self._stopping = threading.Event()

    def stop(self):
        """Safe from any thread."""
        self._stopping.set()
        process = self._process
        if process and process.poll() is None:
            process.kill()

    def run(self, model, picture, mask, size, prompt, count, seed, folder, progress=lambda fraction: None,
            references=()):
        """picture and mask are PNG files in folder; white in mask is what to fill. Returns PNG paths.

        references: more PNG files in folder, to take looks from. Only a model that edits can use them.
        """
        if not MODELS[model].edits:
            references = ()
        steps = MODELS[model].steps
        described = DESCRIBED_OPTIONS.get(model) if prompt.strip().rstrip('.') else None
        return self._run(model, [('-i', picture), ('--mask', mask)], picture, size,
                         fill_prompt(model, prompt, len(references)),
                         ['--steps', str(steps), '--strength', '1'], steps,
                         count, seed, folder, progress, described, references)

    def reimagine(self, model, picture, size, style, amount, text, count, seed, folder,
                  progress=lambda fraction: None):
        """The whole picture again. Returns PNG paths."""
        how = MODELS[model].amounts[amount]
        paths = [('-i', picture)] if how.start else []
        if how.start and not MODELS[model].edits:
            # Without a mask, a model made for filling does not look at the picture at all.
            mask = os.path.join(folder, 'all.png')
            write_white_png(mask, *size)
            paths.append(('--mask', mask))
        return self._run(model, paths, picture, size,
                         reimagine_prompt(model, style, amount, text), how.options, how.steps,
                         count, seed, folder, progress)

    def smile(self, picture, size, who, how, seed, folder, progress=lambda fraction: None):
        """Someone in the picture smiles. Returns PNG paths."""
        steps = MODELS['flux'].steps
        return self._run('flux', [], picture, size, SMILES[who][how], ['--steps', str(steps)], steps,
                         1, seed, folder, progress)

    def _run(self, model, paths, picture, size, prompt, options, steps, count, seed, folder, progress,
             model_options=None, references=()):
        self._stopping.clear()
        engine, here = find_engine(self.own_dir), find_parts(self.own_dir)
        if missing(self.own_dir, model)[0]:
            raise LocalAiError('The image model is not installed.')
        key, model = model, MODELS[model]
        parts = [(option, here[name]) for option, name in model.files.items()]
        if not model.edits:
            parts = [('-m', model_folder(self.own_dir, key, parts))]
        paths = parts + paths
        paths.append(('-o', os.path.join(folder, 'fill-%d.png')))
        if model.edits:
            # The order matters: the prompt calls them picture 1, 2 and 3.
            paths += [('-r', path) for path in (picture, *references)]
        found = computer(self.own_dir)
        args = [engine]
        for option, path in paths:
            args += [option, _plain_path(path, self.own_dir)]
        args += ['-p', prompt, '-W', str(size[0]), '-H', str(size[1]), '-b', str(count), '-s', str(seed),
                 '--diffusion-fa'] + options + (model_options or model.options)
        # On a small card the picture of a large model does not fit all at once, and sd-cli gives up.
        if model.area > SMALL_AREA and qe.vram_gb() < 7:
            args.append('--vae-tiling')
        more = qe._no_window()
        if not qe.WINDOWS:
            def prepare():
                qe._set_pdeathsig()
                if found.kind != 'card':
                    os.nice(10)                 # it takes long, and the person goes on working
            more['preexec_fn'] = prepare
            more['env'] = qe.library_env(os.path.dirname(engine))
            if not os.access(engine, os.X_OK):
                os.chmod(engine, 0o755)
        results = [os.path.join(folder, 'fill-%d.png' % i) for i in range(count)]
        error = ''
        with qe.awake():
            for device in device_options(found):
                error = self._draw(args + device, steps, count, progress, more)
                if self._stopping.is_set():
                    raise Cancelled()
                done = [path for path in results if os.path.isfile(path)]
                if done and not error:
                    return done
                # Integrated graphics can be too weak or have too little memory. The processor never is.
                progress(0)
        raise LocalAiError('The image model failed. %s' % (error or 'See %s' % self.log_path))

    def _draw(self, args, steps, count, progress, more):
        """Runs sd-cli once. Returns what went wrong, empty if nothing did."""
        tail = b''
        with open(self.log_path, 'wb') as log:
            self._process = subprocess.Popen(args, cwd=self.own_dir, stdin=subprocess.DEVNULL,
                                             stdout=subprocess.PIPE, stderr=subprocess.STDOUT, **more)
            job = qe._die_with_us(self._process)    # noqa: F841  kept until the process ends
            done, pending = 0, b''
            # "|=====>   | 2/4 - 1.21s/it". Files are read with the same bar in GB/s, and the picture is taken
            # apart and put together with it as well, before and after the drawing.
            sign = re.compile(rb'\b[1-9]\d*/%d - [\d.]+ ?(?:s/it|it/s)|generating image: (\d+)/\d+' % steps)
            while block := self._process.stdout.read1(4096):
                log.write(block)
                tail = (tail + block)[-4000:]
                pending += block
                end = 0
                for seen in sign.finditer(pending):
                    end = seen.end()
                    done = (int(seen[1]) - 1) * steps if seen[1] else done + 1
                    if not seen[1]:
                        progress(min(1.0, done / (steps * count)))
                pending = pending[end:][-200:]
            self._process.stdout.close()
            code = self._process.wait()
        if not code:
            return ''
        lines = [line for line in tail.decode('utf-8', 'replace').splitlines() if 'ERROR' in line]
        return lines[-1].strip() if lines else 'See %s' % self.log_path
