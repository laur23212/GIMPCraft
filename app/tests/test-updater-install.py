#!/usr/bin/env python3
"""Runs the script which installs updates on Linux, with small shell scripts in
the place of the AppImages.

Usage: test-updater-install.py SCRIPT

The window is only tried where there is a display and GTK for Python.
"""

import concurrent.futures
import hashlib
import json
import os
import shlex
import stat
import subprocess
import sys
import tempfile
import time

SCRIPT = sys.argv[1]

# Presses a button once the window has them.
PRESS = '''
import importlib.util, sys
spec = importlib.util.spec_from_file_location('install', sys.argv[1])
install = importlib.util.module_from_spec(spec)
spec.loader.exec_module(install)
show_end = install.Window.show_end
def pressed(self, *args):
    show_end(self, *args)
    self.GLib.timeout_add(500, getattr(self, sys.argv[3]).clicked)
install.Window.show_end = pressed
installer = install.Installer(sys.argv[2], True)
installer.run()
sys.exit(0 if installer.window else 77)
'''

TEXTS = {name: name for name in (
    'Title', 'Subtitle', 'Closing', 'Backup', 'BackupDetail', 'Installing',
    'InstallingDetail', 'DoneTitle', 'Done', 'DoneDetail', 'FailedTitle',
    'Failed', 'FailedCopyDetail', 'FailedChangedDetail', 'Open', 'Close',
    'Minimize')}


class Try:
    """One installation, in folders with names that are easy to get wrong."""

    def __init__(self, folder, new='ok', relaunch=True):
        self.apps = os.path.join(folder, "Laura's $HOME apps")
        self.work = os.path.join(folder, 'the "updates"')
        os.mkdir(self.apps)
        os.mkdir(self.work)
        self.target = os.path.join(self.apps, 'GIMPCraft 1.AppImage')
        self.package = os.path.join(self.work, 'GIMPCraft-2-x86_64.AppImage')
        self.log = os.path.join(folder, 'log')
        self.environment = os.path.join(folder, 'environment')

        self.write(self.target, 'old', 'ok')
        os.chmod(self.target, 0o744)
        # A download can't be run yet.
        self.write(self.package, 'new', new)
        with open(self.package, 'rb') as file:
            sha256 = hashlib.sha256(file.read()).hexdigest()

        self.settings = {
            'pid': 2 ** 30, 'installer': self.package, 'sha256': sha256,
            'target': self.target, 'relaunch': relaunch, 'texts': TEXTS,
            'workDir': self.work}

    def write(self, path, name, behavior):
        ends = {'ok': 'echo > %s; sleep 1' % shlex.quote(self.path('started-ok')),
                'crash': 'exit 1', 'killed': 'kill -SEGV $$', 'quit': 'exit 0'}
        with open(path, 'w') as file:
            file.write('#!/bin/sh\necho %s >> %s\nenv > %s\n%s\n' % (
                name, shlex.quote(self.log), shlex.quote(self.environment),
                ends[behavior]))

    def path(self, name):
        return os.path.join(self.work, name)

    def start(self, command=None, **environment):
        settings = self.path('install-settings.json')
        with open(settings, 'w') as file:
            json.dump(self.settings, file)
        env = dict(os.environ, DISPLAY=':none')
        env.update(environment)
        env = {name: value for name, value in env.items() if value is not None}
        command = command or [SCRIPT, settings, '--no-window']
        return subprocess.Popen([sys.executable] + command, env=env)

    def run(self, *args, **environment):
        code = self.start(*args, **environment).wait(60)
        # Whoever was started last may still be about to write.
        time.sleep(0.5)
        return code

    def press(self, button):
        settings = self.path('install-settings.json')
        return self.run(['-c', PRESS, SCRIPT, settings, button],
                        DISPLAY=os.environ.get('DISPLAY'))

    def check(self, result, installed, started):
        with open(self.path('install-result')) as file:
            assert file.read() == result, 'result'
        with open(self.target) as file:
            assert f'echo {installed} ' in file.read(), 'installed'
        assert os.access(self.target, os.X_OK), 'can be run'
        try:
            with open(self.log) as file:
                log = file.read().split()
        except FileNotFoundError:
            log = []
        assert log == started, f'started: {log}'
        assert not os.path.exists(self.target + '.update'), 'left behind'
        assert not os.path.exists(self.path('install-running')), 'running'
        assert not os.path.exists(self.path('install-window')), 'window'

    def check_previous(self):
        with open(self.target + '.previous') as file:
            assert 'echo old ' in file.read(), 'previous'


def test_success(folder):
    t = Try(folder)
    # A third copy of an earlier update is replaced.
    with open(t.target + '.previous', 'w') as file:
        file.write('older')
    assert t.run() == 0
    t.check('ok', 'new', ['new'])
    t.check_previous()
    assert not os.path.exists(t.package)
    assert stat.S_IMODE(os.stat(t.target).st_mode) == 0o744


def test_environment(folder):
    t = Try(folder)
    app = '/tmp/.mount_GIMP'
    t.run(APPIMAGE=t.target, APPDIR=app, GTK_PATH=app + '/usr/lib/gtk-3.0',
          LD_PRELOAD=f'{app}/a.so:{app}/b.so', GTK_MODULES='',
          XDG_DATA_DIRS=f'{app}/usr/share/:/usr/local/share:/usr/share',
          PATH=f'{app}/usr/bin/:' + os.environ['PATH'])
    with open(t.environment) as file:
        lines = file.read().splitlines()
    assert not [line for line in lines if app in line], lines
    assert not [line for line in lines
                if line.startswith(('APPIMAGE=', 'APPDIR=', 'GTK_MODULES='))]
    assert 'XDG_DATA_DIRS=/usr/local/share:/usr/share' in lines


def test_not_reopened(folder):
    t = Try(folder, relaunch=False)
    assert t.run() == 0
    t.check('ok', 'new', [])


def test_opened_meanwhile(folder):
    t = Try(folder, relaunch=False)
    with open(t.path('relaunch-after-install'), 'w'):
        pass
    assert t.run() == 0
    t.check('ok', 'new', ['new'])


def test_crash(folder):
    t = Try(folder, new='crash')
    t.run()
    t.check('rolledback', 'old', ['new', 'old'])


def test_killed(folder):
    t = Try(folder, new='killed')
    t.run()
    t.check('rolledback', 'old', ['new', 'old'])


def test_not_a_program(folder):
    """For instance made for another kind of computer."""
    t = Try(folder)
    with open(t.package, 'wb') as file:
        file.write(b'\x7fELF nonsense')
    t.settings['sha256'] = hashlib.sha256(b'\x7fELF nonsense').hexdigest()
    t.run()
    t.check('rolledback', 'old', ['old'])


def test_quit(folder):
    """Closed right away, that is no reason to go back."""
    t = Try(folder, new='quit')
    t.run()
    t.check('ok', 'new', ['new'])


def test_damaged(folder):
    t = Try(folder, relaunch=False)
    with open(t.package, 'a') as file:
        file.write('#')
    assert t.run() == 1
    t.check('failed:changed', 'old', [])
    assert not os.path.exists(t.package)


def test_read_only(folder):
    if os.geteuid() == 0:
        return 'skipped, root can write everywhere'
    t = Try(folder)
    os.chmod(t.apps, 0o555)
    try:
        assert t.run() == 1
    finally:
        os.chmod(t.apps, 0o755)
    t.check('failed:copy', 'old', ['old'])
    # It can be tried again.
    assert os.path.exists(t.package)


def test_no_previous(folder):
    """Nothing is replaced unless it can be put back."""
    t = Try(folder, relaunch=False)
    os.mkdir(t.target + '.previous')
    assert t.run() == 1
    t.check('failed:copy', 'old', [])


def test_waits(folder):
    t = Try(folder)
    gimp = subprocess.Popen(['sleep', '60'])
    t.settings['pid'] = gimp.pid
    helper = t.start()
    time.sleep(1.5)
    with open(t.path('install-running')) as file:
        assert file.read() == str(helper.pid)
    with open(t.target) as file:
        assert 'echo old ' in file.read()
    # Not waited for, as when the program which started GIMP doesn't care.
    gimp.kill()
    assert helper.wait(30) == 0
    gimp.wait()
    t.check('ok', 'new', ['new'])


def test_no_display(folder):
    """The window is wanted, but there is nowhere to show it. GIMP could not
    start either, which would look like a crash."""
    t = Try(folder)
    settings = t.path('install-settings.json')
    assert t.run([SCRIPT, settings], DISPLAY=None, WAYLAND_DISPLAY=None) == 0
    t.check('ok', 'new', [])


def test_window_open(folder):
    t = Try(folder, relaunch=False)
    if t.press('open') == 77:
        return 'skipped, no window here'
    t.check('ok', 'new', ['new'])


def test_window_close(folder):
    t = Try(folder)
    if t.press('close') == 77:
        return 'skipped, no window here'
    t.check('ok', 'new', [])


def test_window_crash(folder):
    t = Try(folder, new='crash')
    if t.press('open') == 77:
        return 'skipped, no window here'
    t.check('rolledback', 'old', ['new', 'old'])


def test_window_damaged(folder):
    t = Try(folder)
    with open(t.package, 'a') as file:
        file.write('#')
    if t.press('open') == 77:
        return 'skipped, no window here'
    t.check('failed:changed', 'old', ['old'])


def attempt(test):
    with tempfile.TemporaryDirectory() as folder:
        try:
            return True, test(folder) or 'ok'
        except Exception as error:
            return False, f'{type(error).__name__}: {error}'


tests = [value for name, value in list(globals().items())
         if name.startswith('test_')]
failed = False
with concurrent.futures.ThreadPoolExecutor(8) as pool:
    for test, (good, text) in zip(tests, pool.map(attempt, tests)):
        print(f'{test.__name__}: {"" if good else "FAILED, "}{text}')
        failed |= not good
sys.exit(failed)
