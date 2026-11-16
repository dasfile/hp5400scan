# SPDX-License-Identifier: GPL-2.0-or-later
# Install the GIMP 2.10 Python-Fu plug-in into the current user's profile.
$ErrorActionPreference = 'Stop'

$Root = Split-Path -Parent $PSScriptRoot
$Source = Join-Path $Root 'tools\gimp\hp5400scan.py'
$DestDir = Join-Path $env:APPDATA 'GIMP\2.10\plug-ins'
$Dest = Join-Path $DestDir 'hp5400scan.py'

if (-not (Test-Path $Source)) {
    throw "plug-in source not found: $Source"
}

New-Item -ItemType Directory -Force $DestDir | Out-Null
Copy-Item -LiteralPath $Source -Destination $Dest -Force
Write-Host "installed: $Dest"
Write-Host "Restart GIMP and use Filters -> HP5400 -> Scan..."
