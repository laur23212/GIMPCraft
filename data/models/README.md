# Models

`object-encoder.onnx` and `object-decoder.onnx` find objects for the Object
Selection and Quick Selection tools (`app/core/gimpobjectfinder.cc`). Everything
runs on the computer of the user, no image is sent anywhere.

They are [MobileSAM](https://github.com/ChaoningZhang/MobileSAM), revision
`f706ad9c4eb7f219c00d9050e46328518ffb65d2`, under the Apache License 2.0 (see
`LICENSE.MobileSAM`). Only the format was changed. To make them again:

    git clone https://github.com/ChaoningZhang/MobileSAM && cd MobileSAM
    pip install torch torchvision timm onnx onnxscript
    PYTHONPATH=. python <gimpcraft>/tools/export-object-model.py \
      weights/mobile_sam.pt <gimpcraft>/data/models

The model of Select Subject is not here, because of its size. `app/dialogs/select-subject.c`
downloads it on first use: [BiRefNet HR Matting](https://github.com/ZhengPeng7/BiRefNet)
by Peng Zheng, under the MIT License, converted by
[PinkPixel](https://huggingface.co/PinkPixel/birefnet-hr-matting-onnx).
