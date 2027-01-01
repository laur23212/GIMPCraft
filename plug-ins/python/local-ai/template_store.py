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

"""Where the files of the templates are: deletes them from this computer, and gets them again from GitHub.

exports: Store
used_by: ready_designs.py, storage.py, storage_window.py, templates.py
related: design-templates/make-catalogue.py writes catalogue.json. app/widgets/gimpdesigns.c looks in the same folder and
         reads the same deleted.txt: keep both the same
rules:   An AppImage and a Flatpak can not be changed, so nothing in them could be deleted. That is why releases only
         have the previews and catalogue.json, and the templates are in a folder of the user. A template that is not
         there and not in deleted.txt is got when somebody uses it.
         Only files of catalogue.json are deleted or written, and a download only counts if its checksum is right.
         Nothing of the GIMP library is used here, the tests run without it.
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | storage | created
"""

import hashlib
import json
import os
import threading
import urllib.request
from concurrent.futures import ThreadPoolExecutor

FOLDER = 'design-templates'
SOURCE = 'https://raw.githubusercontent.com/laur23212/GIMPCraft/'
DELETED = 'deleted.txt'
TIMEOUT_SECONDS = 30
AT_ONCE = 6


class Stopped(Exception):
    pass


def user_folder(user_data):
    return os.path.join(user_data, 'GIMPCraft', FOLDER)


class Store:
    """own: the folder of the user. packaged: what came with the program, which has the previews and the catalogue"""

    def __init__(self, own, packaged, source=SOURCE):
        self.own, self.packaged, self.source = own, packaged, source
        try:
            with open(os.path.join(packaged, 'catalogue.json'), encoding='utf-8') as file:
                catalogue = json.load(file)
        except (OSError, ValueError):
            catalogue = {'files': {}, 'templates': {}}
        self.sizes, self.templates = catalogue['files'], catalogue['templates']

    def files(self, name):
        """What this template needs: itself and its photos"""
        return [name + '.xcf.xz'] + ['pictures/' + picture for picture in self.templates.get(name, ())]

    def _places(self, file):
        return [os.path.join(folder, *file.split('/')) for folder in (self.own, self.packaged)]

    def find(self, file):
        """Its path, or None if it is not on this computer"""
        return next((path for path in self._places(file) if os.path.isfile(path)), None)

    def is_here(self, name):
        return all(self.find(file) for file in self.files(name))

    def size(self, name):
        """Of its download, in bytes"""
        return sum(self.sizes[file][0] for file in self.files(name) if file in self.sizes)

    def used(self, name):
        """What it takes on this computer, in bytes"""
        return sum(os.path.getsize(path) for path in map(self.find, self.files(name)) if path)

    # ---- What the user does not want ----------------------------------------

    def deleted(self):
        try:
            with open(os.path.join(self.own, DELETED), encoding='utf-8') as file:
                return set(file.read().split())
        except (OSError, UnicodeDecodeError):
            return set()

    def _write_deleted(self, names):
        # written in place: the program watches this file
        os.makedirs(self.own, exist_ok=True)
        with open(os.path.join(self.own, DELETED), 'w', encoding='utf-8', newline='\n') as file:
            file.write(''.join(name + '\n' for name in sorted(names)))

    def delete(self, names):
        """Returns how many bytes are free now. A photo that another template also has stays"""
        names = [name for name in names if name in self.templates]
        gone = self.deleted() | set(names)
        needed = {file for name in self.templates if name not in gone for file in self.files(name)}
        self._write_deleted(gone)
        freed = 0
        for file in {file for name in names for file in self.files(name)} - needed:
            for path in self._places(file):
                try:
                    size = os.path.getsize(path)
                    os.remove(path)
                    freed += size
                except OSError:
                    pass                # it is not there, or a part of the program that can not be changed
        return freed

    # ---- From GitHub --------------------------------------------------------

    def _versions(self):
        """Where to look: the files of this version, then the newest ones"""
        try:
            with open(os.path.join(self.packaged, 'version.txt'), encoding='utf-8') as file:
                version = file.read().strip()
        except OSError:
            version = ''
        return (['v' + version] if version and version != '0.0.0' else []) + ['master']

    def _get(self, file):
        size, checksum = self.sizes[file]
        problem = None
        for version in self._versions():
            request = urllib.request.Request('%s%s/%s/%s' % (self.source, version, FOLDER, file),
                                             headers={'User-Agent': 'GIMPCraft'})
            try:
                with urllib.request.urlopen(request, timeout=TIMEOUT_SECONDS) as reply:
                    data = reply.read(size + 1)
            except OSError as error:            # no internet, or not in this version
                problem = problem or error
                continue
            if hashlib.sha256(data).hexdigest() == checksum:
                return data
            problem = OSError('%s: the file on GitHub is another one' % file)
        raise problem

    def get(self, names, progress=lambda done, whole: None, stopped=lambda: False):
        """Those that are complete then are not deleted any more, also if there is an error or a stop later.
        progress comes from several threads, with bytes"""
        names = [name for name in names if name in self.templates]
        missing = sorted({file for name in names for file in self.files(name) if not self.find(file)})
        whole = sum(self.sizes[file][0] for file in missing)
        done, lock, over = [0], threading.Lock(), threading.Event()

        def one(file):
            if over.is_set() or stopped():
                raise Stopped()
            try:
                data = self._get(file)
            except OSError:
                over.set()                      # without internet the others would only wait as long again
                raise
            path = self._places(file)[0]
            part = '%s.%d.part' % (path, threading.get_ident())
            os.makedirs(os.path.dirname(path), exist_ok=True)
            try:
                with open(part, 'wb') as target:
                    target.write(data)
                os.replace(part, path)          # never half a file
            finally:
                if os.path.exists(part):
                    os.remove(part)
            with lock:
                done[0] += len(data)
                progress(done[0], whole)

        problems = []
        with ThreadPoolExecutor(AT_ONCE) as pool:
            for job in [pool.submit(one, file) for file in missing]:
                problem = job.exception()
                if problem:
                    problems.append(problem)
        here = {name for name in names if self.is_here(name)}
        before = self.deleted()
        if before & here:
            self._write_deleted(before - here)
        problems.sort(key=lambda problem: isinstance(problem, Stopped))
        if problems:
            raise problems[0]
