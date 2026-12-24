#!/usr/bin/env python3
"""make-dream-models.py - Makes data/models/dream-*.onnx.

used_by: only by hand, when the networks change
rules:   the files it writes have no numbers in them, only where these are in the
         files that GIMPCraft downloads. So they are small, and the numbers stay
         where their authors published them
needs:   pip install torch diffusers transformers safetensors onnx
usage:   make-dream-models.py UNET.safetensors VAE.safetensors
                              TEXT_ENCODER_AND_TOKENIZER_FOLDER OUTPUT_FOLDER
         with the names that these files have for GIMPCraft: UNET is the one that
         app/core/gimpdreamfile.c writes
agent:   claude-opus-5-6 | anthropic | 2026-12-24 | reimagine | created
"""
import json, os, struct, sys

import numpy as np
import onnx
import torch
from diffusers import AutoencoderKL, UNet2DConditionModel
from diffusers.models.attention_processor import AttnProcessor
from onnx import TensorProto, helper
from torch.nn import functional

PROMPT = 'empty background scenery, nobody, high quality photo'

# what the configuration files of Stable Diffusion 1.5 say
UNET = dict(sample_size=64, in_channels=9, cross_attention_dim=768)
VAE  = dict(block_out_channels=(128, 256, 512, 512), layers_per_block=2,
            down_block_types=('DownEncoderBlock2D',) * 4,
            up_block_types=('UpDecoderBlock2D',) * 4, sample_size=512)


class LookAround:
    """Lets the hole look only at what is around it, not at itself.

    Without that, a hole with the shape of a person gets a new person. The idea is
    from Sun et al., "Attentive Eraser: Unleashing Diffusion Model's Object Removal
    Potential via Self-Attention Redirection Guidance", 2024. Only for the second
    half of the network: in the first half it leaves ghosts.
    """
    AWAY = 20.0

    def __init__(self, holes, level):
        self.holes, self.level = holes, level

    def __call__(self, attn, x, encoder_hidden_states=None, attention_mask=None,
                 temb=None, **others):
        q, k, v = (attn.head_to_batch_dim(f(x)) for f in (attn.to_q, attn.to_k, attn.to_v))
        hole    = self.holes[self.level]
        scores  = torch.bmm(q, k.transpose(1, 2)) * attn.scale
        scores  = scores - self.AWAY * (hole @ hole.transpose(1, 2))
        return attn.to_out[0](attn.batch_to_head_dim(torch.bmm(scores.softmax(-1), v)))


class Unet(torch.nn.Module):
    def __init__(self, unet, text):
        super().__init__()
        self.unet  = unet
        self.holes = [None] * 4
        self.register_buffer('text', text)
        for name, part in unet.named_modules():
            if name.startswith('up_blocks.') and name.endswith('.attn1'):
                part.set_processor(LookAround(self.holes, 3 - int(name.split('.')[1])))

    def forward(self, input, time):
        hole = input[:, 4:5]
        for i in range(4):
            self.holes[i] = hole.flatten(2).transpose(1, 2)
            hole = functional.max_pool2d(hole, 2)
        return self.unet(input, time, self.text, return_dict=False)[0]


class Encoder(torch.nn.Module):
    def __init__(self, vae):
        super().__init__()
        self.vae = vae

    def forward(self, input):
        return self.vae.quant_conv(self.vae.encoder(input))[:, :4]


class Decoder(torch.nn.Module):
    def __init__(self, vae):
        super().__init__()
        self.vae = vae

    def forward(self, input):
        return self.vae.decoder(self.vae.post_quant_conv(input))


def header(path):
    with open(path, 'rb') as f:
        n = struct.unpack('<Q', f.read(8))[0]
        return json.loads(f.read(n)), 8 + n


def external(name, path, entry, base):
    """A tensor whose numbers are in the file @path."""
    kinds = {'F16': TensorProto.FLOAT16, 'F32': TensorProto.FLOAT}
    t = TensorProto(name=name, data_type=kinds[entry['dtype']], dims=entry['shape'])
    t.data_location = TensorProto.EXTERNAL
    begin, end = entry['data_offsets']
    for k, v in (('location', os.path.basename(path)), ('offset', base + begin),
                 ('length', end - begin)):
        t.external_data.add(key=k, value=str(v))
    return t


def export(module, args, names, path, prefix, weights, turned=False,
           skip=('-',)):
    """turned: matrices are stored as they are multiplied, see gimpdreamfile.c"""
    tmp = path + '.tmp'
    axes = {names[0]: {2: 'h', 3: 'w'}, 'output': {2: 'h2', 3: 'w2'}}
    os.makedirs(tmp, exist_ok=True)
    with torch.no_grad():
        # equal ones would be joined, and then get each other's numbers
        for p in module.parameters():
            p.normal_()
        torch.onnx.export(module, args, tmp + '/m.onnx', input_names=names,
                          output_names=['output'], dynamic_axes=axes,
                          opset_version=17, do_constant_folding=False, dynamo=False)
    model = onnx.load(tmp + '/m.onnx')
    head, base = header(weights)
    graph, first, keep, matrices = model.graph, [], [], set()

    for t in graph.initializer:
        key = t.name[len(prefix):] if t.name.startswith(prefix) else None
        if key not in head:
            if np.prod(t.dims) > 1e5:
                sys.exit('not in the file: %s %s' % (t.name, t.dims))
            keep.append(t)
            continue
        assert list(t.dims) == head[key]['shape'], (key, t.dims, head[key])
        entry = head[key]
        if turned and len(t.dims) == 2:
            matrices.add(t.name)
            entry = dict(entry, shape=entry['shape'][::-1])
        half = entry['dtype'] == 'F16'
        name = t.name + '/half' if half else t.name
        keep.append(external(name, weights, entry, base))
        if half:
            first.append(helper.make_node('Cast', [name], [t.name], to=TensorProto.FLOAT))

    used = {t.name.removesuffix('/half') for t in keep}
    lost = [n for n, _ in module.named_parameters()
            if n not in used and not n.startswith(skip)]
    assert not lost, lost

    nodes, same = [], {}
    for n in graph.node:
        if n.op_type == 'Transpose' and n.input[0] in matrices:
            same[n.output[0]] = n.input[0]
            continue
        for i, name in enumerate(n.input):
            n.input[i] = same.get(name, name)
        if matrices & set(n.input):
            if n.op_type == 'Gemm':
                for x in n.attribute:
                    if x.name == 'transB':
                        assert x.i == 1
                        x.i = 0
            else:
                assert n.op_type == 'MatMul' and n.input[1] in same.values(), n
        nodes.append(n)

    nodes = first + nodes
    del graph.initializer[:], graph.node[:]
    graph.initializer.extend(keep)
    graph.node.extend(nodes)
    onnx.save(model, path)
    for f in os.listdir(tmp):
        os.remove(os.path.join(tmp, f))
    os.rmdir(tmp)
    print(path, os.path.getsize(path) // 1000, 'kB')


def get_text(folder):
    from transformers import CLIPTextModel, CLIPTokenizer
    tokens = CLIPTokenizer.from_pretrained(folder + '/tokenizer')(
        PROMPT, padding='max_length', max_length=77, truncation=True, return_tensors='pt')
    model = CLIPTextModel.from_pretrained(folder + '/text_encoder', variant='fp16').float()
    with torch.no_grad():
        return model(tokens.input_ids)[0]


if __name__ == '__main__':
    unet_file, vae_file, text_folder, out = sys.argv[1:]
    text = get_text(text_folder)

    # the numbers do not matter here, only the shapes
    unet = UNet2DConditionModel(**UNET).eval()
    unet.set_attn_processor(AttnProcessor())
    export(Unet(unet, text), (torch.zeros(1, 9, 64, 64), torch.tensor([999.])),
           ['input', 'time'], out + '/dream-unet.onnx', 'unet.', unet_file, turned=True)
    del unet
    vae = AutoencoderKL(**VAE).eval()
    vae.encoder.mid_block.attentions[0].set_processor(AttnProcessor())
    vae.decoder.mid_block.attentions[0].set_processor(AttnProcessor())
    export(Encoder(vae), (torch.zeros(1, 3, 512, 512),), ['input'],
           out + '/dream-encoder.onnx', 'vae.', vae_file,
           skip=('vae.decoder.', 'vae.post_quant_conv.'))
    export(Decoder(vae), (torch.zeros(1, 4, 64, 64),), ['input'],
           out + '/dream-decoder.onnx', 'vae.', vae_file,
           skip=('vae.encoder.', 'vae.quant_conv.'))
