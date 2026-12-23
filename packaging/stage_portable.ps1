# Stages a standalone portable build of OR Studio Pro into dist/ORStudioPro-portable/
# By default, GPLv3 dev FFmpeg binaries are NOT bundled (see THIRD_PARTY_NOTICES.md).
# Pass -IncludeFfmpeg only for local non-commercial/GPL-compliant testing.
param(
    [string]$BuildDir = "build",
    [string]$OutDir = "dist/ORStudioPro-portable",
    [string]$QtBin = "C:\Qt\6.8.3\mingw_64\bin",
    [string]$MingwBin = "C:\Qt\Tools\mingw1310_64\bin",
    [switch]$IncludeFfmpeg
)

$ErrorActionPreference = "Stop"
$RepoRoot = Resolve-Path (Join-Path $PSScriptRoot "..")
$ExeSrc = Join-Path $RepoRoot (Join-Path $BuildDir "ORStudioPro.exe")
$StagePath = Join-Path $RepoRoot $OutDir

if (-not (Test-Path $ExeSrc)) {
    throw "Executable not found at '$ExeSrc'. Build ORStudioPro first with CMake/Ninja."
}

$Windeploy = Join-Path $QtBin "windeployqt.exe"
if (-not (Test-Path $Windeploy)) {
    throw "windeployqt.exe not found at '$Windeploy'."
}

Write-Host "Staging OR Studio Pro portable package -> $StagePath"
if (Test-Path $StagePath) {
    Remove-Item -Path $StagePath -Recurse -Force
}
New-Item -ItemType Directory -Path $StagePath -Force | Out-Null

# 1. Copy main executable
Copy-Item -Path $ExeSrc -Destination (Join-Path $StagePath "ORStudioPro.exe") -Force

# 2. Deploy Qt 6 runtime DLLs, QML modules, and plugins
$env:PATH = "$QtBin;$MingwBin;$env:PATH"
$QmlDir = Join-Path $RepoRoot "ui"
& $Windeploy --release --no-translations --no-compiler-runtime --qmldir $QmlDir (Join-Path $StagePath "ORStudioPro.exe")
if ($LASTEXITCODE -ne 0) {
    throw "windeployqt failed with exit code $LASTEXITCODE"
}

# 3. Ensure MinGW-w64 runtime DLLs are present
foreach ($dll in @("libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll")) {
    $srcDll = Join-Path $MingwBin $dll
    $dstDll = Join-Path $StagePath $dll
    if ((Test-Path $srcDll) -and (-not (Test-Path $dstDll))) {
        Copy-Item -Path $srcDll -Destination $dstDll -Force
    }
}

# 4. Optional local FFmpeg copy (explicit opt-in only)
if ($IncludeFfmpeg) {
    foreach ($tool in @("ffmpeg.exe", "ffprobe.exe")) {
        $cmd = Get-Command $tool -ErrorAction SilentlyContinue
        if ($cmd) {
            Copy-Item -Path $cmd.Source -Destination (Join-Path $StagePath $tool) -Force
            Write-Host "Bundled optional tool: $tool (review THIRD_PARTY_NOTICES.md before redistribution)"
        }
    }
}

# 5. Copy notices and write concise README
Copy-Item -Path (Join-Path $RepoRoot "THIRD_PARTY_NOTICES.md") -Destination (Join-Path $StagePath "THIRD_PARTY_NOTICES.md") -Force
@"
OR Studio Pro v1.0.0 — Portable Windows Edition (x64)
Copyright (C) 2026 hayder ali. All rights reserved.
Package ID: com.hayderali.orstudiopro

Quick Start
-----------
1. Run ORStudioPro.exe.
2. Logs and cache are stored in %LOCALAPPDATA%\ORStudioPro\.
3. Media probing, thumbnails, waveforms, proxy generation, AI scene/silence
   detection, and export invoke ffmpeg.exe and ffprobe.exe. Ensure FFmpeg is
   installed on PATH (or place an LGPL-compliant ffmpeg.exe/ffprobe.exe in this
   folder). See THIRD_PARTY_NOTICES.md for licensing details.

CLI Diagnostics
---------------
  ORStudioPro.exe --smoke-test
  ORStudioPro.exe --version
"@ | Set-Content -Path (Join-Path $StagePath "README.txt") -Encoding UTF8

# 6. Summary
$files = Get-ChildItem -Path $StagePath -Recurse -File
$totalMB = ($files | Measure-Object -Property Length -Sum).Sum / 1MB
$verInfo = (Get-Item (Join-Path $StagePath "ORStudioPro.exe")).VersionInfo
Write-Host ("Staged {0} files ({1:N1} MB)" -f $files.Count, $totalMB)
Write-Host ("Binary: {0} | ProductVersion: {1} | FileVersion: {2} | Company: {3}" -f $verInfo.ProductName, $verInfo.ProductVersion, $verInfo.FileVersion, $verInfo.CompanyName)
