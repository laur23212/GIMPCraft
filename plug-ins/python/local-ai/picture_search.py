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

"""Searches free pictures for the Pictures page of the Studio. The program starts it and talks to it with lines of JSON.

exports: answer, named_copy, main
used_by: app/display/gimpstudiopictures.c
rules:   photo_sources.py knows where to look and what may be downloaded.
         In:  {"id", "do": "search", "words", "kind", "count", "language"} or {"id", "do": "get", "picture", "kind"}.
         Out: {"id", "picture"} for each picture, as soon as its small one is there, then {"id", "done"}.
              {"id", "file"} for a "get". {"id", "error"} instead, if it did not work.
         Not a plug-in: it does not know the program, and ends when the program does.
agent:   claude-opus-5-6 | anthropic | 2026-12-31 | created
"""

import json
import os
import re
import shutil
import sys
import threading

import photo_sources

ICON_SIZE = 640


def named_copy(path, title, folder):
    """A copy with a name that people understand, because the layer gets the name of the file"""
    title = re.sub(r'[^\w\s,()-]', ' ', title)
    title = ' '.join(title.split())[:60].strip(' .-') or 'picture'
    start, extension = os.path.splitext(os.path.basename(path))
    own = os.path.join(folder, 'used', start[:12])
    os.makedirs(own, exist_ok=True)
    named = os.path.join(own, title + ('.png' if extension == '.svg' else extension))
    if not os.path.isfile(named):
        part = named + '.part'
        if extension == '.svg':                     # drawn large, so that its edges are sharp
            import gi
            gi.require_version('GdkPixbuf', '2.0')
            from gi.repository import GdkPixbuf
            GdkPixbuf.Pixbuf.new_from_file_at_scale(path, ICON_SIZE, ICON_SIZE, True).savev(part, 'png', [], [])
        else:
            shutil.copyfile(path, part)
        os.replace(part, named)
    return named


def answer(question, folder, say):
    """say(answer) is called for each answer, maybe on another thread"""
    number, cache = question.get('id'), os.path.join(folder, 'pictures')
    try:
        if question['do'] == 'get':
            picture = photo_sources.Picture(question['picture'])
            say({'id': number, 'file': named_copy(photo_sources.fetch(picture, cache, 'url'), picture['title'], cache)})
            return
        found = photo_sources.search(question['words'], question.get('kind', 'photo'), question.get('count', 24), cache,
                                     photo_sources.read_keys(folder), question.get('language', ''), museums=False)
        known = set(question.get('known') or ())

        def show(picture):
            if picture['small']:
                say({'id': number, 'picture': dict(picture, credit=photo_sources.credit(picture))})
        photo_sources.fetch_small([picture for picture in found if picture['id'] not in known], cache, show)
        say({'id': number, 'done': len(found)})
    except Exception as problem:                    # a thread must not end in silence
        say({'id': number, 'error': str(problem) or type(problem).__name__})


def main():
    folder, lock = sys.argv[1], threading.Lock()

    def say(text):
        with lock:
            print(json.dumps(text), flush=True)
    for line in sys.stdin:
        try:
            question = json.loads(line)
        except ValueError:
            continue
        threading.Thread(target=answer, args=(question, folder, say), daemon=True).start()
    os._exit(0)                                     # the program is gone, nobody waits for a download


if __name__ == '__main__':
    main()
