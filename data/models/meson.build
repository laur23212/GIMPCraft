# The neural networks of the selection tools and of the face effects, see
# README.md
if onnxruntime.found()
  install_data(
    'dream-decoder.onnx',
    'dream-encoder.onnx',
    'dream-unet.onnx',
    'face-detector.onnx',
    'face-mesh.onnx',
    'object-decoder.onnx',
    'object-encoder.onnx',
    'LICENSE.MediaPipe',
    'LICENSE.SAM2',
    'LICENSE.YuNet',
    install_dir: gimpdatadir / 'models',
  )
endif
