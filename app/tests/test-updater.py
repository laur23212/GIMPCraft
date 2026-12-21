#!/usr/bin/env python3
"""Runs test-updater-utils with a web server which misbehaves like real ones.

  /file       supports ranges
  /cut        the same, but every other answer ends before it should
  /no-resume  ends too early the first time, and always starts from 0
  /redirect   sends to /file, like the downloads of GitHub do
"""

import hashlib
import http.server
import os
import random
import re
import subprocess
import sys
import threading

DATA = random.Random(1).randbytes(3 * 1024 * 1024 + 17)
requests = {}


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def reply(self, data, status=200, headers=(), cut=False):
        self.send_response(status)
        for name, value in headers:
            self.send_header(name, value)
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        self.wfile.write(data[:len(data) // 2] if cut else data)
        self.close_connection = True

    def do_GET(self):
        n = requests[self.path] = requests.get(self.path, 0) + 1
        asked = re.fullmatch(r'bytes=(\d+)-', self.headers.get('Range', ''))
        start = int(asked[1]) if asked else 0

        # GitHub answers 403 without one.
        if not self.headers.get('User-Agent', '').startswith('GIMPCraft/'):
            self.reply(b'no user agent', 403)
        elif self.path == '/text':
            self.reply(b'some text')
        elif self.path == '/sha256':
            self.reply(hashlib.sha256(DATA).hexdigest().encode())
        elif self.path == '/size':
            self.reply(str(len(DATA)).encode())
        elif self.path == '/redirect':
            self.reply(b'', 302, [('Location', '/file')])
        elif self.path == '/no-resume':
            self.reply(DATA, cut=n % 2 == 1)
        elif self.path in ('/file', '/cut'):
            cut = self.path == '/cut' and n % 2 == 1
            if start:
                self.reply(DATA[start:], 206, cut=cut, headers=[
                    ('Content-Range', f'bytes {start}-{len(DATA) - 1}/{len(DATA)}')])
            else:
                self.reply(DATA, cut=cut)
        else:
            self.reply(b'not found', 404)


server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
threading.Thread(target=server.serve_forever, daemon=True).start()
env = dict(os.environ,
           GIMP_TEST_UPDATER_SERVER=f'http://127.0.0.1:{server.server_port}')
sys.exit(subprocess.run(sys.argv[1:], env=env).returncode)
