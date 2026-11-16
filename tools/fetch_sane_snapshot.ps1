# SPDX-License-Identifier: GPL-2.0-or-later
# Download the pinned SANE hp5400 snapshot into third_party/sane-hp5400.

param(
    [switch]$Force
)

$ErrorActionPreference = 'Stop'

$Root = Split-Path -Parent $PSScriptRoot
$Dest = Join-Path $Root 'third_party\sane-hp5400'
$Commit = '7bf6abe2bd1b1cb916aa87b6a377a7ee70313eb3'
$Base = "https://gitlab.com/sane-project/backends/-/raw/$Commit/backend"

$Files = @(
    'hp5400.c',
    'hp5400.h',
    'hp5400_internal.c',
    'hp5400_internal.h',
    'hp5400_sane.c',
    'hp5400_sanei.c',
    'hp5400_debug.c',
    'hp5400_debug.h',
    'hp5400_xfer.h'
)

New-Item -ItemType Directory -Force $Dest | Out-Null

foreach ($f in $Files) {
    $out = Join-Path $Dest $f
    if ((Test-Path $out) -and -not $Force) {
        Write-Host "skip $f"
        continue
    }
    Write-Host "fetch $f"
    & curl.exe -L --fail --max-time 120 -o $out "$Base/$f"
    if ($LASTEXITCODE -ne 0) { throw "failed to fetch $f" }
}

$Source = @"
Source: https://gitlab.com/sane-project/backends
Commit: $Commit
Date: 2026-11-12
Files: hp5400*.c, hp5400*.h
License: GPL-2.0-or-later with SANE linking exception (see file headers)

hp5400_sane.c and hp5400.c are included for reference and are not compiled
in v0.1. The portable code path uses hp5400_internal.c + hp5400_sanei.c.
"@

$SourcePath = Join-Path $Dest 'SOURCE.md'
[IO.File]::WriteAllText($SourcePath, $Source, (New-Object Text.UTF8Encoding($false)))
Write-Host "done: $Dest"
