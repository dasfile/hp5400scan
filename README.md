<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# hp5400scan — HP ScanJet 5400C/5470C/5490C on Windows 10/11 without a kernel driver

[Русская версия](README.ru.md)

A small user-space driver + CLI + GUI + GIMP plug-in for old **HP ScanJet
5400C Series** flatbeds on modern 64-bit Windows. The scanner is driven
directly over **WinUSB + libusb-1.0**, using the protocol ported from the
open-source SANE `hp5400` backend. **No kernel-mode driver is required** — the
only setup step is pointing the device at WinUSB once (Zadig).

If you have one of these scanners in a drawer and no working software for it,
this is an alternative to hunting for 20-year-old HP PrecisionScan installers
(and to running a Windows 2000 VM just to scan a document).

> This is **not** a universal TWAIN driver. It is a Windows port of the SANE
> `hp5400` backend plus its own CLI, GUI, GIMP plug-in and ICC profiling tool.

![GUI](docs/images/gui.png)

## Quick start (5 steps)

1. Download the Release zip and unpack it **into a writable folder**
   (Downloads/Documents), not into `C:\Program Files` — the GUI writes logs and
   scans next to the executable.
2. Connect the scanner (USB + power).
3. Bind the device to **WinUSB** with [Zadig](https://zadig.akeo.ie/) (x64):
   `Options → List All Devices` → `HP Scanjet 5400C Series` (`03F0` `1105`) →
   `WinUSB (v6.1.7600.16385)` → `Install Driver`.
   Afterwards the scanner disappears from WIA/TWAIN — that is expected.
4. Run `diagnose.bat`; it must print `doctor: scanner ready (WinUSB + libusb)`.
5. Start `hp5400gui.exe` (or `scan_document.bat`).

The executables are **not code-signed**: on first launch SmartScreen may show
“Windows protected your PC” → `More info` → `Run anyway`.

Details: `START-HERE.txt` and `docs/install.md` inside the archive.

## What you get

| Component | Description |
|---|---|
| `hp5400scan.exe` | CLI: `--smoke`, `--preview`, `--scan`, `--doctor`, `--dry-run`, `--version` |
| `hp5400gui.exe` | native WinAPI GUI: profiles, 75 dpi preview with a selection frame, live log, cancel |
| `hp5400profile.exe` | builds an input ICC profile from scanned colour patches, reports ΔE00 |
| `diagnose.bat` | USB/WinUSB check without moving the carriage |
| `scan_*.bat` | ready-made document / photo / preview scans |
| `tools\gimp\hp5400scan.py` | GIMP 2.10 Python-Fu plug-in (`Filters → HP5400 → Scan...`) |

Colour modes: **Built-in curves** (default), **No correction (raw)**, or your
own **input ICC profile** (converted to sRGB and tagged, so files look right in
any viewer).

## Hardware and protocol

| Parameter | Value |
|---|---|
| Model | HP ScanJet 5470c (reported as 5400C Series) |
| VID:PID | `03F0:1105` (also `03F0:1005`) |
| Firmware seen | `SilitekIBlizd C3 ScannerV0.84` |
| USB | 1.1 full speed |
| Driver | WinUSB (installed with Zadig) |
| Protocol source | SANE `hp5400` backend (GPL-2.0-or-later + SANE exception) |

## Requirements

- 64-bit Windows 10 or 11 (UCRT). Windows 7 is not supported.
- The scanner itself; USB cable and power supply.
- Zadig (one-time driver binding). Nothing else is installed system-wide.

To build: WinLibs GCC x64 (UCRT), CMake, MSYS2 (for libusb/lcms2 build
scripts). See below.

## Build from source

```powershell
# one-time: libusb and lcms2 are built from source into third_party\
.\tools\build_libusb.ps1
.\tools\build_lcms2.ps1

cmake -S . -B build -G "MinGW Makefiles" `
  -DCMAKE_C_COMPILER=C:/mingw64/bin/gcc.exe
cmake --build build -j
```

Release archive (same file list as CI):

```powershell
.\tools\package_release.ps1 -Version 0.1.1
# dist\hp5400scan-v0.1.1-win64.zip
```

Verified from a fresh clone: a clean checkout is ~1.2 MB, the build scripts
download libusb/lcms2 sources themselves, and the resulting `dist` archive
contains no scans, no patches and no personal profiles.

Optional: `-DHP5400_WITH_LCMS2=OFF` builds without ICC support (two colour
modes instead of three).

## CLI

```powershell
.\hp5400scan.exe --smoke                    # read firmware, no carriage movement
.\hp5400scan.exe --doctor                   # USB/WinUSB diagnostics (same as diagnose.bat)
.\hp5400scan.exe --dry-run --dpi 300        # print resolved parameters, don't scan
.\hp5400scan.exe --preview --output preview.png
.\hp5400scan.exe --scan --dpi 300 --mode color `
  --area 0,0,216,297 --output scan.png
```

- `--area x,y,w,h` with `--area-unit mm|cm|in|px` (default `mm`);
  `px` means output pixels at the current `--dpi` (`mm = px * 25.4 / dpi`).
- `--mode color|gray|lineart`; `--sharpen N` (0…200, off by default);
  `--brightness`/`--contrast` in −100…100.
- Output: `.png`, `.jpg` or `.ppm`.
- `--icc profile.icc` applies an input profile (built-in curves are disabled,
  result is converted to sRGB and tagged); `--icc-intent`, `--no-srgb-tag`.
- `--export-icc out.icc` dumps the built-in tone curves as a matrix-shaper ICC.
- `--no-color` disables tone curves and the colour matrix (`--raw` is a
  deprecated alias). `--gamma`, `--invert`, `--swap-rb`, `--color-offset` are
  diagnostics.
- 2400 dpi is an experimental CLI-only mode (USB 1.1 makes it slow).

## Colour and profiling

Three modes in the GUI and CLI: built-in curves, raw, or an input ICC.
Profiles are built from scans of colour patches (RAL Design, Caparol, or any
chart described by a CSV) with `hp5400profile.exe` — all files stay in one
folder:

```powershell
.\hp5400profile.exe stats . --lint
.\hp5400profile.exe build . --out caparol.icc --report report.md
.\hp5400profile.exe check . --holdout Lachs_100,Viola_110
```

- `stats --lint` checks the HLC codes in file names against the measurements
  (catches typos like `L55` vs `L75`) and reports a top-to-bottom illumination
  gradient per patch;
- `build` fits a 3×3 matrix + per-channel TRC, writes ΔE00 statistics and an
  optional Markdown report; `--holdout` keeps patches out of the fit;
- `check` validates the profile on those held-out patches.

The profile is **device- and lamp-specific**: name it with a date and rebuild
after replacing the lamp. It is deliberately colorimetric — no “vivid” look is
applied; do taste adjustments in GIMP/post-processing.

Guides: [docs/profiling.md](docs/profiling.md) (walkthrough),
[docs/hp5400profile.md](docs/hp5400profile.md) (CLI reference),
[docs/color.md](docs/color.md) (theory). An example profile is in
[profiles/](profiles/README.md).

## GUI

```powershell
.\hp5400gui.exe
```

Profiles A4/Photo/Preview/Custom, 75 dpi preview with a resizable selection
frame (drag, `Lock size`, exact `x,y,w,h`, presets, `Next patch`), Units
mm/cm/in/px, Sharpen and tone options, colour mode with an ICC picker, live log,
cancel, timestamped output, overwrite confirmation. See [docs/gui.md](docs/gui.md).

## GIMP plug-in

```powershell
.\tools\install_gimp_plugin.ps1
# restart GIMP → Filters → HP5400 → Scan...
```

Requires GIMP 2.10 x64 with Python-Fu. The plug-in can pass an optional ICC
profile (dialog field or `HP5400SCAN_ICC`). See [docs/gimp.md](docs/gimp.md).

> **Status of the plug-in:** it was verified to load, register the menu entry
> and launch the scanner, but it has **not been sufficiently tested** by the
> author on real day-to-day work. Treat it as experimental: if something goes
> wrong, use the GUI or the CLI instead.

## Status and limitations

- Flatbed only: no transparency adapter / film scanning.
- USB 1.1 hardware: 300 dpi is comfortable, 600 dpi is slow, 2400 dpi is
  experimental (CLI only).
- Windows 10/11 x64 only (UCRT); no 32-bit and no Windows 7.
- Metamerism is unavoidable with a CCFL lamp: neutral and moderate colours
  profile well (ΔE00 ≈ 1–3), saturated blues/greens/reds worse (ΔE00 4–10).
  A scanner is not a spectrophotometer.
- The GUI and the CLI are exercised on the author's hardware; the GIMP plug-in
  is **experimental** (see above).
- Not a TWAIN/WIA driver: other applications cannot see the scanner. A TWAIN
  data source is a possible future step.

## Documentation

Detailed guides are currently in Russian (translations welcome):

| Document | Content |
|---|---|
| [START-HERE.txt](START-HERE.txt) | first-run checklist |
| [docs/install.md](docs/install.md) | WinUSB/Zadig, driver state, first scan |
| [docs/troubleshooting.md](docs/troubleshooting.md) | “device not found”, dark scans, USB issues |
| [docs/gui.md](docs/gui.md) | GUI controls, area frame, units, ICC picker |
| [docs/gimp.md](docs/gimp.md) | GIMP plug-in installation and options |
| [docs/color.md](docs/color.md) | colour pipeline, ICC, D65/D50, limitations |
| [docs/profiling.md](docs/profiling.md) | step-by-step patch profiling |
| [docs/hp5400profile.md](docs/hp5400profile.md) | profiler CLI reference |
| [docs/performance.md](docs/performance.md) | speed at 75/150/300/600 dpi |
| [docs/protocol-notes.md](docs/protocol-notes.md) | USB protocol notes |
| [PLAN.md](PLAN.md) | development log and decisions |

## Credits

- **Ivan Rodionov** — initiator of the project, requirements and specification,
  hardware testing, scanner research.
- Development assistance (code, documentation, tests) — AI model
  **deepseek-v4.1-flash-1017**.
- The USB protocol is ported from the SANE `hp5400` backend:
  Martijn van Oosterhout, Thomas Soumarmon, Henning Meier-Geinitz,
  Bertrik Sikken, Ralph Little — see [AUTHORS](AUTHORS).
- Third-party libraries: libusb-1.0, Little CMS 2, stb_image/stb_image_write —
  see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## License

**GPL-2.0-or-later**. Full text in [LICENSE](LICENSE) and [COPYING](COPYING).
Files ported from SANE keep their original copyright headers and the
GPL-2.0-or-later + SANE linking exception.
