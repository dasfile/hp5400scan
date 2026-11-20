# SPDX-License-Identifier: GPL-2.0-or-later
# Build Little CMS 2.16 (MIT) as a static library with WinLibs GCC.
param(
    [switch]$Force
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$Root = Split-Path -Parent $PSScriptRoot
$ThirdParty = Join-Path $Root 'third_party'
$Tar = Join-Path $ThirdParty 'lcms2-2.16.tar.gz'
$Src = Join-Path $ThirdParty 'lcms2-2.16'
$Build = Join-Path $ThirdParty 'lcms2-build'
$Prefix = Join-Path $ThirdParty 'lcms2'
$Url = 'https://github.com/mm2/Little-CMS/releases/download/lcms2.16/lcms2-2.16.tar.gz'
$Gcc = if ($env:HP5400_GCC) { $env:HP5400_GCC } else { 'C:\mingw64\bin\gcc.exe' }
$Cmake = if ($env:HP5400_CMAKE) { $env:HP5400_CMAKE } else { 'C:\mingw64\bin\cmake.exe' }

New-Item -ItemType Directory -Force $ThirdParty | Out-Null

if ((Test-Path (Join-Path $Prefix 'lib\liblcms2.a')) -and
    (Test-Path (Join-Path $Prefix 'include\lcms2.h')) -and -not $Force) {
    Write-Host "lcms2 already built: $Prefix"
    exit 0
}

if (-not (Test-Path $Tar)) {
    Write-Host "Downloading lcms2..."
    & curl.exe -L --fail --silent --show-error --max-time 300 -o $Tar $Url
    if ($LASTEXITCODE -ne 0) { throw "curl failed with exit code $LASTEXITCODE" }
}

if (-not (Test-Path $Src)) {
    $ErrorActionPreference = 'Continue'
    Push-Location $ThirdParty
    & tar.exe -xzf (Split-Path -Leaf $Tar)
    $tarRc = $LASTEXITCODE
    Pop-Location
    $ErrorActionPreference = 'Stop'
    if ($tarRc -ne 0) { throw "tar failed with exit code $tarRc" }
}

if (Test-Path $Build) { Remove-Item -LiteralPath $Build -Recurse -Force }

$Bash = if ($env:HP5400_BASH) { $env:HP5400_BASH } else { 'C:\msys64\usr\bin\bash.exe' }
$GccDir = Split-Path -Parent $Gcc
if (-not (Test-Path $Bash)) { throw "MSYS2 bash not found: $Bash" }

$RootPosix = (& $Bash -lc "cygpath -u '$Root'").Trim()
if (-not $RootPosix) { throw "failed to convert path to MSYS2: $Root" }

$Configure = @'
set -e
export PATH=__GCCDIR__:$PATH
cd __ROOT__/third_party/lcms2-2.16
./configure --host=x86_64-w64-mingw32 --prefix="__ROOT__/third_party/lcms2" --disable-shared --enable-static CFLAGS="-O2"
'@

$BuildStep = @'
set -e
export PATH=__GCCDIR__:$PATH
cd __ROOT__/third_party/lcms2-2.16
make -j4
make install
'@

# Configure and make are separate bash invocations: MSYS2 autoconf can re-exec
# the shell, which drops the remaining lines of a combined script.
$ErrorActionPreference = 'Continue'
foreach ($script in @($Configure, $BuildStep)) {
    $text = $script.Replace('__ROOT__', $RootPosix)
    $text = $text.Replace('__GCCDIR__', $GccDir.Replace('\', '/'))
    $text = $text -replace "`r`n", "`n"
    & $Bash -lc $text 2>&1 | Write-Host
    $rc = $LASTEXITCODE
    if ($rc -ne 0) {
        $ErrorActionPreference = 'Stop'
        throw "lcms2 build failed with exit code $rc"
    }
}
$ErrorActionPreference = 'Stop'

$Lib = Join-Path $Prefix 'lib\liblcms2.a'
$Header = Join-Path $Prefix 'include\lcms2.h'
if (-not (Test-Path $Lib)) { throw "missing $Lib" }
if (-not (Test-Path $Header)) { throw "missing $Header" }
Write-Host "lcms2 built successfully: $Lib"
