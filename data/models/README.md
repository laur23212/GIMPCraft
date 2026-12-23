# Models

`object-encoder.onnx` and `object-decoder.onnx` find objects for the Object
Selection and Quick Selection tools (`app/core/gimpobjectfinder.cc`). Everything
runs on the computer of the user, no image is sent anywhere.

They are [SAM 2.1](https://github.com/facebookresearch/sam2) by Meta, in its
small size, under the Apache License 2.0 (see `LICENSE.SAM2`). They come from the
ONNX files of
[onnx-community/sam2.1-hiera-small-ONNX](https://huggingface.co/onnx-community/sam2.1-hiera-small-ONNX),
revision `e0218acf80c8609ba2c7e53ef9666927653193fa`. Only the format was changed:
the weights are still stored in 16 bits, but calculated with in 32 bits, which is
much faster on processors. To make them again, get `vision_encoder_fp16.onnx`,
`prompt_encoder_mask_decoder_fp16.onnx` and their `.onnx_data` files, and then:

    pip install onnx numpy
    python <gimpcraft>/tools/export-object-model.py \
      <folder with the files> <gimpcraft>/data/models

The model of Select Subject is not here, because of its size. `app/dialogs/select-subject.c`
downloads it on first use: [BEN2 Base](https://github.com/PramaLLC/BEN2) by Prama LLC,
under the MIT License.

`face-detector.onnx` and `face-mesh.onnx` find faces and what is in them, for the
face effects and the portrait jobs of Easy Mode (`app/core/gimpfacefinder.cc`):

- [YuNet](https://github.com/opencv/opencv_zoo/tree/main/models/face_detection_yunet)
  by Shiqi Yu, `face_detection_yunet_2023mar.onnx`, under the MIT License (see
  `LICENSE.YuNet`).
- The [face mesh with attention](https://github.com/google/mediapipe/tree/master/mediapipe/modules/face_landmark)
  of MediaPipe, Copyright The MediaPipe Authors, under the Apache License 2.0
  (see `LICENSE.MediaPipe`), as
  [converted by PINTO0309](https://github.com/PINTO0309/PINTO_model_zoo/tree/main/282_face_landmark_with_attention).

What removes people from photos is also downloaded on first use, by
`app/dialogs/remove-object.c`: [LaMa](https://github.com/advimman/lama), Copyright
Samsung Research, under the Apache License 2.0, as
[converted by OpenCV](https://huggingface.co/opencv/inpainting_lama).
