"""server.py — Serves the app to a browser, and finds objects like ObjectFinder.java,
and runs the small networks like Networks.java.

exports: main(folder, port)
used_by: tests/run.sh, tests/test_app.py
rules:   The preparation and the answers have to stay the same as in ObjectFinder.java
         and Networks.java.
agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android app | created
"""
import base64, io, json, os, sys
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import numpy as np

MODELS = os.path.join(os.path.dirname(__file__), '..', '..', 'data', 'models')
state = {}


def look(body):
    import onnxruntime as ort
    from PIL import Image
    if 'e' not in state:
        state['e'] = ort.InferenceSession(os.path.join(MODELS, 'object-encoder.onnx'))
        state['d'] = ort.InferenceSession(os.path.join(MODELS, 'object-decoder.onnx'))
    x = np.asarray(Image.open(io.BytesIO(body)).convert('RGB').resize((1024, 1024)), np.float32)
    x = ((x - [123.675, 116.28, 103.53]) / [58.395, 57.12, 57.375]).astype(np.float32).transpose(2, 0, 1)[None]
    names = [o.name for o in state['e'].get_outputs()]
    state['seen'] = dict(zip(names, state['e'].run(None, {'pixel_values': x})))
    return {}


def find(body):
    p = np.array(json.loads(body), np.float32)
    s, m, _ = state['d'].run(None, {'input_points': (p[:, :2] * 1024)[None, None], 'input_labels': p[:, 2].astype(np.int64)[None, None],
                                    'input_boxes': np.zeros((1, 0, 4), np.float32), **state['seen']})
    masks = np.clip(np.round(m[0, 0] * 10), -127, 127).astype(np.int8)
    return {'scores': [float(v) for v in s[0, 0]], 'masks': base64.b64encode(masks.tobytes()).decode()}


def net(name, body):
    import onnxruntime as ort
    file = os.path.join(os.path.join(os.path.dirname(__file__), '..', 'models') if name == 'fill' else MODELS, name + '.onnx')
    if name == 'fill' and not os.path.exists(file):
        return {}
    if name not in state:
        state[name] = ort.InferenceSession(file)
    x, text = np.frombuffer(body, np.uint8), lambda a: base64.b64encode(a.tobytes()).decode()
    if name == 'fill':
        x = x.reshape(4, 512, 512)
        out = state[name].run(None, {'image': x[None, :3].astype(np.float32) / 255, 'mask': (x[None, 3:] > 127).astype(np.float32)})[0]
        return {'picture': text(np.clip(np.round(out[0]), 0, 255).astype(np.uint8))}
    size = {'face-detector': 640, 'face-mesh': 192}[name]
    x = x.reshape(1, 3, size, size).astype(np.float32) / (1 if size == 640 else 255)
    s = state[name]
    return {o.name: text(v.astype(np.float32)) for o, v in zip(s.get_outputs(), s.run(None, {s.get_inputs()[0].name: x}))}


class Handler(SimpleHTTPRequestHandler):
    extensions_map = {**SimpleHTTPRequestHandler.extensions_map, '.wasm': 'application/wasm', '.js': 'text/javascript'}

    def do_GET(self):
        # what the tests want GitHub to answer
        if self.path == '/update/releases':
            self.send_response(200); self.send_header('Content-Type', 'application/json'); self.end_headers(); self.wfile.write(json.dumps(state.get('releases', [])).encode()); return
        super().do_GET()

    def do_POST(self):
        body = self.rfile.read(int(self.headers['Content-Length']))
        if self.path.startswith('/update/'):
            state.setdefault('updates', []).append((self.path, body.decode()))
            self.send_response(200); self.end_headers(); self.wfile.write(b'{}'); return
        try:
            out = json.dumps(net(self.path[5:], body) if self.path.startswith('/net/') else {'/finder/look': look, '/finder/find': find}[self.path](body)).encode()
        except Exception as e:
            self.send_response(500); self.end_headers(); self.wfile.write(str(e).encode()); return
        self.send_response(200); self.send_header('Content-Type', 'application/json'); self.end_headers(); self.wfile.write(out)

    def log_message(self, *a):
        pass


def main(folder, port=8765):
    os.chdir(folder)
    return ThreadingHTTPServer(('127.0.0.1', port), Handler)


if __name__ == '__main__':
    main(sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 8765).serve_forever()
