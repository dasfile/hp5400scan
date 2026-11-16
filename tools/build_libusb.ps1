# SPDX-License-Identifier: GPL-2.0-only
# Build libusb-1.0.30 with WinLibs GCC via MSYS2 bash/make.

$ErrorActionPreference = 'Stop'

$Root = Split-Path -Parent $PSScriptRoot
$ThirdParty = Join-Path $Root 'third_party'
$Tar = Join-Path $ThirdParty 'libusb-1.0.30.tar.bz2'
$Src = Join-Path $ThirdParty 'libusb-1.0.30'
$Prefix = Join-Path $ThirdParty 'libusb'
$Url = 'https://github.com/libusb/libusb/releases/download/v1.0.30/libusb-1.0.30.tar.bz2'
$Bash = 'C:\msys64\usr\bin\bash.exe'

New-Item -ItemType Directory -Force $ThirdParty | Out-Null

if (Test-Path (Join-Path $Prefix 'lib\libusb-1.0.a')) {
    Write-Host "libusb already built: $Prefix"
    exit 0
}

if (-not (Test-Path $Tar)) {
    Write-Host "Downloading libusb..."
    & curl.exe -L --fail --max-time 300 -o $Tar $Url
    if ($LASTEXITCODE -ne 0) { throw "curl failed with exit code $LASTEXITCODE" }
}

if (-not (Test-Path $Bash)) { throw "MSYS2 bash not found: $Bash" }

$RootPosix = (& $Bash -lc "cygpath -u '$Root'").Trim()
if (-not $RootPosix) { throw "failed to convert path to MSYS2: $Root" }

$Script = @'
set -e
export PATH=/c/mingw64/bin:$PATH
cd __ROOT__
cd third_party
if [ ! -d libusb-1.0.30 ]; then
  tar -xjf libusb-1.0.30.tar.bz2
fi
cd libusb-1.0.30
./configure \
  --host=x86_64-w64-mingw32 \
  --prefix="$PWD/../libusb" \
  --disable-shared \
  --enable-static \
  CFLAGS="-O2 -Wall"
make -j4
make install
'@
$Script = $Script.Replace('__ROOT__', $RootPosix)

& $Bash -lc $Script
if ($LASTEXITCODE -ne 0) { throw "libusb build failed with exit code $LASTEXITCODE" }

$Lib = Join-Path $Prefix 'lib\libusb-1.0.a'
$Header = Join-Path $Prefix 'include\libusb-1.0\libusb.h'
if (-not (Test-Path $Lib)) { throw "missing $Lib" }
if (-not (Test-Path $Header)) { throw "missing $Header" }
Write-Host "libusb built successfully: $Lib"
