# SPDX-License-Identifier: GPL-2.0-or-later
# Build and package a Windows x64 release zip.
param(
    [string]$Version = "0.1.1",
    [switch]$KeepStage
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$Root = Split-Path -Parent $PSScriptRoot
$Build = Join-Path $Root 'build-release-pkg'
$Dist = Join-Path $Root 'dist'
$Stage = Join-Path $Dist "hp5400scan-v$Version-win64"
$Zip = Join-Path $Dist "hp5400scan-v$Version-win64.zip"
$List = Join-Path $Root 'packaging\release-files.txt'

& (Join-Path $PSScriptRoot 'build_libusb.ps1')
if ($LASTEXITCODE -ne 0) { throw "libusb build failed" }

& (Join-Path $PSScriptRoot 'build_lcms2.ps1')
if ($LASTEXITCODE -ne 0) { throw "lcms2 build failed" }

if (Test-Path $Build) { Remove-Item -Recurse -Force $Build }
if (Test-Path $Stage) { Remove-Item -Recurse -Force $Stage }
New-Item -ItemType Directory -Force $Stage | Out-Null

# Native tools write compiler warnings to stderr; with ErrorActionPreference
# Stop, PowerShell 5.1 turns them into exceptions. Exit codes are checked
# explicitly, so warnings must not abort the script.
$ErrorActionPreference = 'Continue'
cmake -S $Root -B $Build -G "MinGW Makefiles" `
  -DCMAKE_C_COMPILER=C:/mingw64/bin/gcc.exe `
  -DCMAKE_MAKE_PROGRAM=C:/mingw64/bin/mingw32-make.exe `
  -DCMAKE_BUILD_TYPE=Release 2>&1 | Write-Host
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed" }

cmake --build $Build -j 2>&1 | Write-Host
if ($LASTEXITCODE -ne 0) { throw "build failed" }
$ErrorActionPreference = 'Stop'

foreach ($line in (Get-Content -LiteralPath $List)) {
    $rel = $line.Trim()
    if ($rel -eq '' -or $rel.StartsWith('#')) { continue }
    if ($rel.StartsWith('%BUILD%')) {
        $name = $rel.Substring('%BUILD%'.Length).TrimStart('\', '/')
        $source = Join-Path $Build $name
        $destRel = $name
    } else {
        $source = Join-Path $Root $rel
        $destRel = $rel
    }
    if (-not (Test-Path -LiteralPath $source)) {
        throw "release file not found: $source"
    }
    $dest = Join-Path $Stage $destRel
    New-Item -ItemType Directory -Force (Split-Path -Parent $dest) | Out-Null
    Copy-Item -LiteralPath $source -Destination $dest -Force
}

$Strip = 'C:\mingw64\bin\strip.exe'
if (Test-Path $Strip) {
    foreach ($exe in @('hp5400scan.exe', 'hp5400gui.exe', 'hp5400profile.exe')) {
        $path = Join-Path $Stage $exe
        if (Test-Path -LiteralPath $path) {
            & $Strip $path
        }
    }
}

$Hashes = Get-ChildItem $Stage -Recurse -File |
    Where-Object { $_.Name -ne 'SHA256SUMS.txt' } |
    Sort-Object FullName |
    ForEach-Object {
        $h = Get-FileHash -Algorithm SHA256 -LiteralPath $_.FullName
        "{0}  {1}" -f $h.Hash.ToLower(),
            $_.FullName.Substring($Stage.Length + 1).Replace('\', '/')
    }
$Hashes | Set-Content -Encoding ASCII (Join-Path $Stage 'SHA256SUMS.txt')

if (Test-Path $Zip) { Remove-Item -LiteralPath $Zip -Force }
Compress-Archive -Path (Join-Path $Stage '*') -DestinationPath $Zip -CompressionLevel Optimal

if (-not $KeepStage) {
    Remove-Item -LiteralPath $Stage -Recurse -Force
    Remove-Item -LiteralPath $Build -Recurse -Force
}

Write-Host "Release: $Zip"
if ($KeepStage) {
    Write-Host "Staging kept: $Stage"
    Write-Host "Build kept:   $Build"
}
