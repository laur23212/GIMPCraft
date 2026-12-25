#!/usr/bin/env python3
"""models.py — Gets the network that fills holes, and makes it a little smaller.

exports: run as a program: models.py, writes models/fill.onnx beside this file
used_by: .github/workflows/android.yml, app/build.gradle.kts
related: app/dialogs/remove-object.c — the desktop downloads the same file, when it is used
         first. The app has no access to the internet, so it has to be in the package.
rules:   The file, its size and its checksum have to be the ones of remove-object.c.
         Needs: pip install onnx onnxruntime numpy
agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android retouch | created
"""
import hashlib, os, re, sys, urllib.request
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))


def source():
    """The address and the checksum, from the code of the desktop."""
    s = open(os.path.join(HERE, '..', 'app', 'dialogs', 'remove-object.c'), encoding='utf-8').read()
    part = s[s.index('quick_files[]'):]
    part = part[:part.index('};')]
    words = re.findall(r'"([^"]*)"', part)
    url = ''.join(words[:next(i for i, w in enumerate(words) if w.endswith('.onnx')) + 1])
    return url, next(w for w in words if re.fullmatch('[0-9a-f]{64}', w))


def halve(model):
    """Large tables of numbers get 16 bits, and are made 32 bits again when it is opened."""
    import onnx
    from onnx import TensorProto, helper, numpy_helper
    def smaller(t):
        x = numpy_helper.to_array(t) if t.data_type == TensorProto.FLOAT and np.prod(t.dims) >= 1024 else None
        return None if x is None or np.abs(x).max() > 60000 else x.astype(np.float16)

    def widen(name):
        return helper.make_node('Cast', [name + '.half'], [name], name=name + '.cast', to=TensorProto.FLOAT)

    nodes, inputs = [], {i.name for i in model.graph.input}
    for t in model.graph.initializer:
        x = None if t.name in inputs else smaller(t)
        if x is not None:
            nodes.append(widen(t.name))
            t.CopyFrom(numpy_helper.from_array(x, t.name + '.half'))
    for n in model.graph.node:
        value = next((a for a in n.attribute if n.op_type == 'Constant' and a.name == 'value'), None)
        x = smaller(value.t) if value else None
        if x is None:
            nodes.append(n)
            continue
        name = n.output[0]
        nodes += [helper.make_node('Constant', [], [name + '.half'], value=numpy_helper.from_array(x)), widen(name)]
    nodes = [onnx.NodeProto.FromString(n.SerializeToString()) for n in nodes]
    del model.graph.node[:]
    model.graph.node.extend(nodes)
    return model


def main():
    import onnx, onnxruntime as ort
    url, checksum = source()
    data = open(sys.argv[1], 'rb').read() if len(sys.argv) > 1 else urllib.request.urlopen(url, timeout=600).read()
    if hashlib.sha256(data).hexdigest() != checksum:
        sys.exit('The file is not the one that was expected: ' + url)
    small = halve(onnx.load_from_string(data)).SerializeToString()

    rng = np.random.default_rng(1)
    image = np.repeat(np.repeat(rng.random((1, 3, 32, 32), np.float32), 16, 2), 16, 3)
    mask = np.zeros((1, 1, 512, 512), np.float32)
    mask[..., 180:330, 200:300] = 1
    a, b = (ort.InferenceSession(m).run(None, {'image': image, 'mask': mask})[0] for m in (data, small))
    worst = np.abs(a - b).max()
    print(f'{len(data) / 1e6:.0f} MB, now {len(small) / 1e6:.0f} MB, the largest difference is {worst:.2f} of 255')
    if worst > 6:
        sys.exit('The smaller network draws something else')
    os.makedirs(os.path.join(HERE, 'models'), exist_ok=True)
    with open(os.path.join(HERE, 'models', 'fill.onnx'), 'wb') as f:
        f.write(small)


if __name__ == '__main__':
    main()
