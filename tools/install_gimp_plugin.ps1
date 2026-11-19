# SPDX-License-Identifier: GPL-2.0-or-later
# Install the GIMP 2.10 Python-Fu plug-in into the current user's profile.
param(
    [string]$ExePath = '',
    [string]$IccPath = ''
)

$ErrorActionPreference = 'Stop'

$Root = Split-Path -Parent $PSScriptRoot
$Source = Join-Path $Root 'tools\gimp\hp5400scan.py'
$DestDir = Join-Path $env:APPDATA 'GIMP\2.10\plug-ins'
$Dest = Join-Path $DestDir 'hp5400scan.py'

if (-not (Test-Path -LiteralPath $Source)) {
    throw "plug-in source not found: $Source"
}

if (-not $ExePath) {
    $candidates = @(
        (Join-Path $Root 'hp5400scan.exe'),
        (Join-Path $Root 'build\hp5400scan.exe'),
        (Join-Path $Root 'build-release-pkg\hp5400scan.exe')
    )
    $ExePath = $candidates | Where-Object { Test-Path -LiteralPath $_ } |
        Select-Object -First 1
}

if ($ExePath -and (Test-Path -LiteralPath $ExePath)) {
    $ExePath = (Resolve-Path -LiteralPath $ExePath).Path
    [Environment]::SetEnvironmentVariable('HP5400SCAN_EXE', $ExePath, 'User')
    Write-Host "HP5400SCAN_EXE = $ExePath (user environment)"
} else {
    Write-Warning 'hp5400scan.exe not found; set HP5400SCAN_EXE manually.'
}

if ($IccPath) {
    if (Test-Path -LiteralPath $IccPath) {
        $IccPath = (Resolve-Path -LiteralPath $IccPath).Path
        [Environment]::SetEnvironmentVariable('HP5400SCAN_ICC', $IccPath, 'User')
        Write-Host "HP5400SCAN_ICC = $IccPath (user environment)"
    } else {
        Write-Warning "ICC profile not found: $IccPath"
    }
}

New-Item -ItemType Directory -Force $DestDir | Out-Null
Copy-Item -LiteralPath $Source -Destination $Dest -Force
Write-Host "installed: $Dest"
Write-Host "Restart GIMP and use Filters -> HP5400 -> Scan..."
