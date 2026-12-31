# The neural networks of the selection tools, the face effects and of what reads
# texts, see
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
    'subject-guess.bin',
    'text-detector.onnx',
    'text-reader.onnx',
    'LICENSE.MediaPipe',
    'LICENSE.PaddleOCR',
    'LICENSE.SAM2',
    'LICENSE.YuNet',
    install_dir: gimpdatadir / 'models',
  )
endif
