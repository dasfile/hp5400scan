# SPDX-License-Identifier: GPL-2.0-or-later
# Build and package a Windows x64 release zip.
param(
    [string]$Version = "0.1.0"
)

$ErrorActionPreference = 'Stop'

$Root = Split-Path -Parent $PSScriptRoot
$Build = Join-Path $Root 'build-release-pkg'
$Dist = Join-Path $Root 'dist'
$Stage = Join-Path $Dist "hp5400scan-v$Version-win64"
$Zip = Join-Path $Dist "hp5400scan-v$Version-win64.zip"

& (Join-Path $PSScriptRoot 'build_libusb.ps1')
if ($LASTEXITCODE -ne 0) { throw "libusb build failed" }

if (Test-Path $Build) { Remove-Item -Recurse -Force $Build }
if (Test-Path $Stage) { Remove-Item -Recurse -Force $Stage }
New-Item -ItemType Directory -Force $Stage | Out-Null
New-Item -ItemType Directory -Force (Join-Path $Stage 'tools\gimp') | Out-Null
New-Item -ItemType Directory -Force (Join-Path $Stage 'docs\images') | Out-Null

cmake -S $Root -B $Build -G "MinGW Makefiles" `
  -DCMAKE_C_COMPILER=C:/mingw64/bin/gcc.exe `
  -DCMAKE_MAKE_PROGRAM=C:/mingw64/bin/mingw32-make.exe `
  -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed" }

cmake --build $Build -j
if ($LASTEXITCODE -ne 0) { throw "build failed" }

Copy-Item (Join-Path $Build 'hp5400scan.exe') $Stage -Force
Copy-Item (Join-Path $Build 'hp5400gui.exe') $Stage -Force
Copy-Item (Join-Path $Root 'scan_preview.bat') $Stage -Force
Copy-Item (Join-Path $Root 'scan_document.bat') $Stage -Force
Copy-Item (Join-Path $Root 'scan_photo.bat') $Stage -Force
Copy-Item (Join-Path $Root 'README.md') $Stage -Force
Copy-Item (Join-Path $Root 'PLAN.md') $Stage -Force
Copy-Item (Join-Path $Root 'LICENSE') $Stage -Force
Copy-Item (Join-Path $Root 'COPYING') $Stage -Force
Copy-Item (Join-Path $Root 'THIRD_PARTY_NOTICES.md') $Stage -Force
Copy-Item (Join-Path $Root 'AUTHORS') $Stage -Force
Copy-Item (Join-Path $Root 'CHANGELOG.md') $Stage -Force
Copy-Item (Join-Path $Root 'tools\gimp\hp5400scan.py') (Join-Path $Stage 'tools\gimp') -Force
Copy-Item (Join-Path $Root 'tools\install_gimp_plugin.ps1') (Join-Path $Stage 'tools') -Force
Copy-Item (Join-Path $Root 'docs\*.md') (Join-Path $Stage 'docs') -Force
Copy-Item (Join-Path $Root 'docs\images\*') (Join-Path $Stage 'docs\images') -Force
Copy-Item (Join-Path $Root 'LICENSES') (Join-Path $Stage 'LICENSES') -Recurse -Force

$Strip = 'C:\mingw64\bin\strip.exe'
if (Test-Path $Strip) {
    & $Strip (Join-Path $Stage 'hp5400scan.exe')
    & $Strip (Join-Path $Stage 'hp5400gui.exe')
}

$Hashes = Get-ChildItem $Stage -Recurse -File |
    Where-Object { $_.Extension -in '.exe', '.py' } |
    ForEach-Object {
        $h = Get-FileHash -Algorithm SHA256 -LiteralPath $_.FullName
        "{0}  {1}" -f $h.Hash.ToLower(), $_.FullName.Substring($Stage.Length + 1)
    }
$Hashes | Set-Content -Encoding ASCII (Join-Path $Stage 'SHA256SUMS.txt')

if (Test-Path $Zip) { Remove-Item -LiteralPath $Zip -Force }
Compress-Archive -Path (Join-Path $Stage '*') -DestinationPath $Zip -CompressionLevel Optimal
Write-Host "Release: $Zip"
