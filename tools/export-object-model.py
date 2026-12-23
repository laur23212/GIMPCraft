#!/usr/bin/env python3
"""export-object-model.py — Convert SAM 2.1 to data/models/object-*.onnx.

exports: main()
used_by: none
rules:   input and output names must match app/core/gimpobjectfinder.cc
         data/models/README.md says where the source files come from
agent:   claude-opus-5-6 | anthropic | 2026-12-22 | object-selection | created
         claude-opus-5-6 | anthropic | 2026-12-23 | smarter-selection | SAM 2.1
         instead of MobileSAM
message: processors emulate float16, slowly. Weights stay float16 with a Cast each,
         which halves the files; ONNX Runtime folds the casts when it loads them
"""

import sys

import numpy as np
import onnx
from onnx import TensorProto, helper, numpy_helper

FILES = {
    "vision_encoder_fp16.onnx": "object-encoder.onnx",
    "prompt_encoder_mask_decoder_fp16.onnx": "object-decoder.onnx",
}


def to_float32(tensor):
    values = numpy_helper.to_array(tensor).astype(np.float32)
    tensor.CopyFrom(numpy_helper.from_array(values, tensor.name))


def calculate_in_float32(graph):
    """Changes everything but the large weights."""
    for tensor in graph.initializer:
        if tensor.data_type == TensorProto.FLOAT16 and np.prod(tensor.dims) < 256:
            to_float32(tensor)

    for value in list(graph.input) + list(graph.output):
        if value.type.tensor_type.elem_type == TensorProto.FLOAT16:
            value.type.tensor_type.elem_type = TensorProto.FLOAT

    # they are only hints, and wrong now
    del graph.value_info[:]

    for node in graph.node:
        for attribute in node.attribute:
            if attribute.type == onnx.AttributeProto.GRAPH:
                calculate_in_float32(attribute.g)
            elif (attribute.type == onnx.AttributeProto.TENSOR and
                  attribute.t.data_type == TensorProto.FLOAT16):
                to_float32(attribute.t)
            elif (node.op_type == "Cast" and attribute.name == "to" and
                  attribute.i == TensorProto.FLOAT16):
                attribute.i = TensorProto.FLOAT


def convert(source, target):
    model = onnx.load(source)
    graph = model.graph
    casts = []

    calculate_in_float32(graph)

    for tensor in graph.initializer:
        if tensor.data_type == TensorProto.FLOAT16:
            name = tensor.name
            tensor.name = name + ".half"
            casts.append(helper.make_node("Cast", [tensor.name], [name],
                                          to=TensorProto.FLOAT))

    nodes = list(graph.node)
    del graph.node[:]
    graph.node.extend(casts + nodes)
    onnx.checker.check_model(model)
    onnx.save(model, target)


def main():
    source, target = sys.argv[1:3]

    for name, new_name in FILES.items():
        convert(f"{source}/{name}", f"{target}/{new_name}")


if __name__ == "__main__":
    main()
