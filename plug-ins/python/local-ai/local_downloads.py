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
"""What the Local AI plug-in downloads, for the list of optional features. Does not use GIMP.

exports: FEATURES, own_paths(), status(), install(), remove()
used_by: local-ai.py, for app/dialogs/optional-features.c; storage.py
rules:   remove() only deletes what GIMPCraft has downloaded itself. Models of Dafin, LM Studio, ComfyUI and
         others are used, but they are not ours.
agent:   claude-opus-5-6 | anthropic | 2026-12-26 | optional features | created
"""

import os
import re
import shutil

import fill_engine as fe
import qwen_engine as qe

FEATURES = ('fill', 'chat')     # AI Fill with AI Reimagine, and the assistant
ENGINE_GB = 0.1

# 'folders' has second names for the files of a model, see model_folder() of fill_engine.py: as long as they are there,
# deleting the first ones frees nothing
_FOLDERS = {'fill': ('fill-engine', 'folders'), 'chat': ('engine',)}


def _is_fill_part(name):
    return any(re.search(pattern, name, re.I) for pattern, *_rest in fe.PARTS.values())


def _own_files(own_dir, feature):
    """What GIMPCraft has downloaded for it, also what is not complete."""
    folder = os.path.join(own_dir, 'models')
    names = os.listdir(folder) if os.path.isdir(folder) else []
    files = [os.path.join(folder, name) for name in sorted(names)
             if _is_fill_part(re.sub(r'\.part$', '', name)) == (feature == 'fill')]
    # The archive of the program, if that download was stopped.
    names = os.listdir(own_dir) if os.path.isdir(own_dir) else []
    return files + [os.path.join(own_dir, name) for name in sorted(names)
                    if name.endswith('.part') and name.startswith('sd-' if feature == 'fill' else 'llama-')]


def own_paths(own_dir, feature):
    """All files and folders that remove() deletes"""
    return _own_files(own_dir, feature) + [os.path.join(own_dir, folder) for folder in _FOLDERS[feature]]


def _size(path):
    if os.path.isfile(path):
        return os.path.getsize(path)
    return sum(os.path.getsize(os.path.join(root, file)) for root, _dirs, files in os.walk(path) for file in files)


def chat_models(own_dir):
    """The models that can write. AI Fill has a Qwen for itself, which is not meant for that."""
    fill = {os.path.realpath(path) for path in _own_files(own_dir, 'fill')}
    return [model for model in qe.find_models(own_dir)
            if not model.path or os.path.realpath(model.path) not in fill]


def _chat_needs(own_dir):
    """(needs a model, needs the program)"""
    models = chat_models(own_dir)
    if any(model.kind != 'gguf' for model in models):
        return False, False                     # Ollama and LM Studio run it themselves
    return not models, not qe.find_engines(own_dir)


def status(own_dir, feature):
    """(MB to download, 0 if it is ready; MB that remove() would free; name of the model)"""
    if feature == 'fill':
        model = fe.recommend_model(own_dir)
        needed, name = fe.missing(own_dir, model)[1], fe.MODELS[model].title
    else:
        need_model, need_engine = _chat_needs(own_dir)
        needed, name = need_model * qe.DEFAULT_MODEL_GB + need_engine * ENGINE_GB, qe.DEFAULT_MODEL_NAME
    freed = sum(map(_size, _own_files(own_dir, feature))) + _size(os.path.join(own_dir, _FOLDERS[feature][0]))
    return round(needed * 1000), -(-freed // 1000000), name


def install(own_dir, feature, progress, cancelled, **api):
    """progress gets one fraction for everything."""
    if feature == 'fill':
        fe.download_missing(own_dir, fe.recommend_model(own_dir), progress, cancelled, **api)
        return
    need_model, need_engine = _chat_needs(own_dir)
    total = need_model * qe.DEFAULT_MODEL_GB + need_engine * ENGINE_GB
    before = 0

    def part(size):
        return lambda done, whole: progress(min(1.0, (before + size * done / whole) / total) if whole else 0)

    if need_engine:
        qe.download_engine(own_dir, qe.vram_gb() >= 4, part(ENGINE_GB), cancelled, **api)
        before = ENGINE_GB
    if need_model:
        qe.download_model(own_dir, part(qe.DEFAULT_MODEL_GB), cancelled, **api)


def remove(own_dir, feature):
    for path in own_paths(own_dir, feature):
        if os.path.isdir(path):
            shutil.rmtree(path)
        elif os.path.lexists(path):
            os.remove(path)
