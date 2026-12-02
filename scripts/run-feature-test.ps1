# Isolated test workspace; the normal config directory is not used.
param(
    [Parameter(Mandatory = $true)][string]$Frames,
    [int]$Port = 8081
)
$ErrorActionPreference = 'Stop'
$taskRoot = Split-Path -Parent $PSScriptRoot
$taskExe = Join-Path $taskRoot 'build/Release/cppdetector.exe'
$taskData = Join-Path $taskRoot 'artifacts/mobilenetv2-demo'
if (-not (Test-Path -LiteralPath $Frames -PathType Container)) { throw "Frames directory not found: $Frames" }
if (-not (Test-Path -LiteralPath $taskExe)) { throw 'Build Release first.' }
if (-not (Test-Path -LiteralPath (Join-Path $taskRoot 'models/mobilenetv2-12.onnx'))) { throw 'Run scripts/setup-feature-model.ps1 first.' }
New-Item -ItemType Directory -Force -Path $taskData | Out-Null
Write-Host "Isolated MobileNetV2 test UI: http://localhost:$Port"
& $taskExe --frames $Frames --data $taskData --web (Join-Path $taskRoot 'web') --port $Port
exit $LASTEXITCODE
