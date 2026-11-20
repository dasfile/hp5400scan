# SPDX-License-Identifier: GPL-2.0-or-later
# Build libusb-1.0.30 with WinLibs GCC via MSYS2 bash/make.

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$Root = Split-Path -Parent $PSScriptRoot
$ThirdParty = Join-Path $Root 'third_party'
$Tar = Join-Path $ThirdParty 'libusb-1.0.30.tar.bz2'
$Src = Join-Path $ThirdParty 'libusb-1.0.30'
$Prefix = Join-Path $ThirdParty 'libusb'
$Url = 'https://github.com/libusb/libusb/releases/download/v1.0.30/libusb-1.0.30.tar.bz2'
$Bash = if ($env:HP5400_BASH) { $env:HP5400_BASH } else { 'C:\msys64\usr\bin\bash.exe' }
$Gcc = if ($env:HP5400_GCC) { $env:HP5400_GCC } else { 'C:\mingw64\bin\gcc.exe' }
$GccDir = Split-Path -Parent $Gcc

New-Item -ItemType Directory -Force $ThirdParty | Out-Null

if (Test-Path (Join-Path $Prefix 'lib\libusb-1.0.a')) {
    Write-Host "libusb already built: $Prefix"
    exit 0
}

if (-not (Test-Path $Tar)) {
    Write-Host "Downloading libusb..."
    & curl.exe -L --fail --silent --show-error --max-time 300 -o $Tar $Url
    if ($LASTEXITCODE -ne 0) { throw "curl failed with exit code $LASTEXITCODE" }
}

if (-not (Test-Path $Bash)) { throw "MSYS2 bash not found: $Bash" }

$RootPosix = (& $Bash -lc "cygpath -u '$Root'").Trim()
$GccDirPosix = (& $Bash -lc "cygpath -u '$GccDir'").Trim()
if (-not $RootPosix) { throw "failed to convert path to MSYS2: $Root" }
if (-not $GccDirPosix) { throw "failed to convert GCC path to MSYS2: $GccDir" }

$Configure = @'
set -e
export PATH=__GCC__:$PATH
cd __ROOT__/third_party
if [ ! -d libusb-1.0.30 ]; then
  tar -xjf libusb-1.0.30.tar.bz2
fi
cd libusb-1.0.30
./configure --host=x86_64-w64-mingw32 --prefix="$PWD/../libusb" --disable-shared --enable-static CFLAGS="-O2 -Wall"
'@

$Build = @'
set -e
export PATH=__GCC__:$PATH
cd __ROOT__/third_party/libusb-1.0.30
make -j4
make install
'@

# Configure and make run in separate bash invocations: MSYS2 autoconf may
# re-exec the shell, which would silently drop the remaining lines of a
# combined script ("make install" then never runs). Compiler warnings on
# stderr must not abort the script, hence Continue + explicit exit-code check.
$ErrorActionPreference = 'Continue'
foreach ($script in @($Configure, $Build)) {
    $text = $script.Replace('__ROOT__', $RootPosix).Replace('__GCC__', $GccDirPosix)
    $text = $text -replace "`r`n", "`n"
    & $Bash -lc $text 2>&1 | Write-Host
    $rc = $LASTEXITCODE
    if ($rc -ne 0) {
        $ErrorActionPreference = 'Stop'
        throw "libusb build failed with exit code $rc"
    }
}
$ErrorActionPreference = 'Stop'

$Lib = Join-Path $Prefix 'lib\libusb-1.0.a'
$Header = Join-Path $Prefix 'include\libusb-1.0\libusb.h'
if (-not (Test-Path $Lib)) { throw "missing $Lib" }
if (-not (Test-Path $Header)) { throw "missing $Header" }
Write-Host "libusb built successfully: $Lib"
