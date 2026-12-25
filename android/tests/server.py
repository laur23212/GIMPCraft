"""server.py — Serves the app to a browser, and finds objects like ObjectFinder.java.

exports: main(folder, port)
used_by: tests/run.sh, tests/test_app.py
rules:   The preparation and the answers have to stay the same as in ObjectFinder.java.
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


class Handler(SimpleHTTPRequestHandler):
    extensions_map = {**SimpleHTTPRequestHandler.extensions_map, '.wasm': 'application/wasm', '.js': 'text/javascript'}

    def do_POST(self):
        body = self.rfile.read(int(self.headers['Content-Length']))
        out = json.dumps({'/finder/look': look, '/finder/find': find}[self.path](body)).encode()
        self.send_response(200); self.send_header('Content-Type', 'application/json'); self.end_headers(); self.wfile.write(out)

    def log_message(self, *a):
        pass


def main(folder, port=8765):
    os.chdir(folder)
    return ThreadingHTTPServer(('127.0.0.1', port), Handler)


if __name__ == '__main__':
    main(sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 8765).serve_forever()
