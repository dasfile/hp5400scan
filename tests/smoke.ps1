# SPDX-License-Identifier: GPL-2.0-or-later
$ErrorActionPreference = 'Stop'

$Root = Split-Path -Parent $PSScriptRoot
$Exe = Join-Path $Root 'build\hp5400scan.exe'

if (-not (Test-Path $Exe)) {
    throw "executable not found: $Exe"
}

& $Exe --smoke --verbose
if ($LASTEXITCODE -ne 0) {
    throw "smoke failed with exit code $LASTEXITCODE"
}

Write-Host "smoke OK"
