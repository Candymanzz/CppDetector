# Downloads the pinned, Apache-2.0 ONNX Model Zoo MobileNetV2 weights. No Python runtime.
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$taskRoot = Split-Path -Parent $PSScriptRoot
$taskModelDir = Join-Path $taskRoot 'models'
$taskModel = Join-Path $taskModelDir 'mobilenetv2-12.onnx'
$taskHash = 'c0c3f76d93fa3fd6580652a45618618a220fced18babf65774ed169de0432ad5'
New-Item -ItemType Directory -Force -Path $taskModelDir | Out-Null
if ((Test-Path -LiteralPath $taskModel) -and (Get-FileHash -LiteralPath $taskModel -Algorithm SHA256).Hash.ToLowerInvariant() -eq $taskHash) {
    Write-Host 'MobileNetV2 model already verified.'
    exit 0
}
$taskTemp = $taskModel + '.download'
Invoke-WebRequest -UseBasicParsing 'https://media.githubusercontent.com/media/onnx/models/main/validated/vision/classification/mobilenet/model/mobilenetv2-12.onnx' -OutFile $taskTemp
if ((Get-FileHash -LiteralPath $taskTemp -Algorithm SHA256).Hash.ToLowerInvariant() -ne $taskHash) {
    throw "Model SHA-256 mismatch; existing model was not replaced. Download: $taskTemp"
}
Move-Item -LiteralPath $taskTemp -Destination $taskModel -Force
Write-Host 'MobileNetV2 model downloaded and SHA-256 verified.'
