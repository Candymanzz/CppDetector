# MobileNetV2 feature model

Run `powershell -ExecutionPolicy Bypass -File scripts/setup-feature-model.ps1`.
The weights are downloaded separately, ignored by Git and checked against SHA-256:
`c0c3f76d93fa3fd6580652a45618618a220fced18babf65774ed169de0432ad5` (13,964,571 bytes).

Source: [ONNX Model Zoo](https://github.com/onnx/models/tree/main/validated/vision/classification/mobilenet).
Model: `mobilenetv2-12.onnx`, ImageNet pretrained, Apache-2.0 (see adjacent license).
Preprocessing: RGB / 255, subtract per-channel Gaussian illumination (sigma 6 source
pixels) and add 0.5, then mean `[.485,.456,.406]`, std `[.229,.224,.225]`.
This local contrast transform is part of the experiment, not the original ImageNet
classification preprocessing. The experiment requests `Add_15` and `Conv_20`
(24-channel stride-4 residual and 32-channel stride-8 projection maps) on a 96x96
source crop resized to 64x64 for inference.
The native-resolution detail guard is separate. Classification and later layers are not executed.
The fixed model path is set at CMake configure time. `CPPDETECTOR_FEATURE_MODEL`
can override it for relocatable installs; a missing/incompatible model preserves raw comparison
and reports `feature_error`. No model is downloaded during inspection.
