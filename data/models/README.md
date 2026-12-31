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

`subject-guess.bin` gives the first answer of Select Subject, in a second instead of
ten (`app/core/gimpsubjectguess.c`). It is a very small network of our own, 14000
numbers on top of what `object-encoder.onnx` sees. `tools/make-subject-guess.py`
trained it with 75 free photos and the answers of BEN2 for them. It has the same
license as GIMPCraft.

`face-detector.onnx` and `face-mesh.onnx` find faces and what is in them, for the
face effects and the portrait jobs of Easy Mode (`app/core/gimpfacefinder.cc`):

- [YuNet](https://github.com/opencv/opencv_zoo/tree/main/models/face_detection_yunet)
  by Shiqi Yu, `face_detection_yunet_2023mar.onnx`, under the MIT License (see
  `LICENSE.YuNet`).
- The [face mesh with attention](https://github.com/google/mediapipe/tree/master/mediapipe/modules/face_landmark)
  of MediaPipe, Copyright The MediaPipe Authors, under the Apache License 2.0
  (see `LICENSE.MediaPipe`), as
  [converted by PINTO0309](https://github.com/PINTO0309/PINTO_model_zoo/tree/main/282_face_landmark_with_attention).

`text-detector.onnx` and `text-reader.onnx` read the texts of a picture, for "Make
Editable" (`app/core/gimptextfinder.cc`). They are the small models of
[PP-OCRv6](https://github.com/PaddlePaddle/PaddleOCR), Copyright PaddlePaddle
Authors, under the Apache License 2.0 (see `LICENSE.PaddleOCR`), as converted to
ONNX for [RapidOCR](https://github.com/RapidAI/RapidOCR) 3.10.1. The letters they
know, also the Romanian ones, are listed in the metadata of the reader.

What removes people from photos is also downloaded on first use, by
`app/dialogs/remove-object.c`: [LaMa](https://github.com/advimman/lama), Copyright
Samsung Research, under the Apache License 2.0, as
[converted by OpenCV](https://huggingface.co/opencv/inpainting_lama).

The AI that draws something new in their place needs three more files, which are
also downloaded on first use:

- [Stable Diffusion 1.5 Inpainting](https://huggingface.co/stable-diffusion-v1-5/stable-diffusion-inpainting),
  the `unet` and the `vae`, under the CreativeML Open RAIL-M license. It allows
  every use but the harmful ones it lists.
- [LCM-LoRA](https://huggingface.co/latent-consistency/lcm-lora-sdv1-5) for it, under
  the CreativeML Open RAIL++-M license.

`dream-unet.onnx`, `dream-encoder.onnx` and `dream-decoder.onnx` describe how these
numbers are used and where in the downloaded files each of them is, but do not
contain them. GIMPCraft joins the `unet` and the LoRA into one file after the
download, because that takes a third of the memory. `tools/make-dream-models.py` makes them. The description of the
picture that is wanted ("an empty background") is in `dream-unet.onnx`, as what
the text encoder of Stable Diffusion made of it. The network is also
changed so that it does not draw a new person where one was removed.
