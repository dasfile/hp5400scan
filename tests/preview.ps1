# SPDX-License-Identifier: GPL-2.0-or-later
$ErrorActionPreference = 'Stop'

$Root = Split-Path -Parent $PSScriptRoot
$Exe = Join-Path $Root 'build\hp5400scan.exe'
$Out = Join-Path $Root 'output.ppm'

if (-not (Test-Path $Exe)) {
    throw "executable not found: $Exe"
}

if (Test-Path $Out) { Remove-Item -LiteralPath $Out -Force }

& $Exe --preview --verbose
if ($LASTEXITCODE -ne 0) {
    throw "preview failed with exit code $LASTEXITCODE"
}
if (-not (Test-Path $Out)) {
    throw "output.ppm not created"
}

$magic = Get-Content -LiteralPath $Out -TotalCount 1
if ($magic -ne 'P6') {
    throw "output.ppm is not P6 (got: $magic)"
}

Write-Host "preview OK: $Out"
