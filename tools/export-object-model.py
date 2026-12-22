#!/usr/bin/env python3
"""export-object-model.py — Convert MobileSAM weights to data/models/*.onnx.

exports: main()
used_by: none
rules:   input and output names must match app/core/gimpobjectfinder.cc
         run it from a checkout of https://github.com/ChaoningZhang/MobileSAM
agent:   claude-opus-5-6 | anthropic | 2026-12-22 | object-selection | created
message: weights are stored as float16 with a Cast each, which halves the files;
         ONNX Runtime folds the casts when it loads them
"""

import sys

import numpy as np
import onnx
from onnx import TensorProto, helper, numpy_helper
import torch

from mobile_sam import sam_model_registry
from mobile_sam.utils.onnx import SamOnnxModel


class Decoder(SamOnnxModel):
    """Returns all the masks at low resolution, GIMPCraft does the rest."""

    @torch.no_grad()
    def forward(self, embedding, points, labels):
        sparse = self._embed_points(points, labels)
        dense = self.model.prompt_encoder.no_mask_embed.weight.reshape(1, -1, 1, 1)
        return self.model.mask_decoder.predict_masks(
            image_embeddings=embedding,
            image_pe=self.model.prompt_encoder.get_dense_pe(),
            sparse_prompt_embeddings=sparse,
            dense_prompt_embeddings=dense.expand(1, -1, 64, 64))


def shrink(path):
    model = onnx.load(path)
    graph = model.graph
    casts = []

    for tensor in list(graph.initializer):
        values = numpy_helper.to_array(tensor)
        if tensor.data_type != TensorProto.FLOAT or values.size < 256:
            continue
        half = numpy_helper.from_array(values.astype(np.float16), tensor.name + ".half")
        graph.initializer.remove(tensor)
        graph.initializer.append(half)
        casts.append(helper.make_node("Cast", [half.name], [tensor.name],
                                      to=TensorProto.FLOAT))

    nodes = list(graph.node)
    del graph.node[:]
    graph.node.extend(casts + nodes)
    onnx.checker.check_model(model)
    onnx.save(model, path)


def main():
    weights, folder = sys.argv[1:3]
    sam = sam_model_registry["vit_t"](weights).eval()

    torch.onnx.export(sam.image_encoder, torch.zeros(1, 3, 1024, 1024),
                      folder + "/object-encoder.onnx",
                      input_names=["image"], output_names=["embedding"],
                      opset_version=17, dynamo=False)
    torch.onnx.export(Decoder(sam, False),
                      (torch.zeros(1, 256, 64, 64), torch.rand(1, 5, 2) * 1024,
                       torch.tensor([[2., 3., 1., 0., -1.]])),
                      folder + "/object-decoder.onnx",
                      input_names=["embedding", "points", "labels"],
                      output_names=["masks", "scores"],
                      dynamic_axes={"points": {1: "n"}, "labels": {1: "n"}},
                      opset_version=17, dynamo=False)

    shrink(folder + "/object-encoder.onnx")
    shrink(folder + "/object-decoder.onnx")


if __name__ == "__main__":
    main()
