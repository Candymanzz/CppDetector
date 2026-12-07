param(
    [string]$Frames,
    [string]$Output,
    [ValidateRange(-1,9)][int]$Camera = -1,
    [ValidateRange(0,2147483647)][int]$Limit = 0,
    [switch]$InjectDefect,
    [string]$ExePath,
    [string]$DataDir,
    [ValidateRange(1,8)][int]$OpenCvThreads = 1
)
$ErrorActionPreference = 'Stop'
$projectDir = Split-Path -Parent $PSScriptRoot
if (-not $Frames) { $Frames = Join-Path $projectDir 'frames36' }
if (-not $DataDir) { $DataDir = $projectDir }
if (-not $Output) {
    $Output = Join-Path $projectDir ('artifacts\inspection-' + (Get-Date -Format 'yyyyMMdd-HHmmssfff') + '.jsonl')
}
if (-not $ExePath) {
    $candidates = @('build\diagnostics\cppdetector.exe', 'build\Release\cppdetector.exe') |
        ForEach-Object { $candidate = Join-Path $projectDir $_; if (Test-Path -LiteralPath $candidate) { Get-Item -LiteralPath $candidate } }
    $newest = $candidates | Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1
    if (-not $newest) { throw 'Build cppdetector first, or pass -ExePath.' }
    $ExePath = $newest.FullName
}
$Frames = (Get-Item -LiteralPath $Frames).FullName.TrimEnd([char[]]'\/')
$Output = [System.IO.Path]::GetFullPath($Output)
$reportArgs = @('--frames', $Frames, '--data', $DataDir, '--report', $Output, '--opencv-threads', "$OpenCvThreads")
if ($Camera -ge 0) { $reportArgs += @('--camera', "$Camera") }
if ($Limit -gt 0) { $reportArgs += @('--limit', "$Limit") }
if ($InjectDefect) { $reportArgs += '--defect' }
Write-Host "Executable: $ExePath"
& $ExePath @reportArgs
$reportExitCode = $LASTEXITCODE
Write-Host "Report: $Output"
Write-Host "Summary: $Output.summary.json"
exit $reportExitCode
