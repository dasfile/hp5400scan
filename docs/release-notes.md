<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# hp5400scan v0.1.1

Use **HP ScanJet 5400C / 5470C / 5490C** scanners on Windows 10/11 x64 without
the original kernel driver: WinUSB + libusb, protocol ported from SANE
`hp5400`. No kernel-mode driver is installed — just a one-time WinUSB binding.

Initiator and specification: Ivan Rodionov.
Development assistance: AI model deepseek-v4.1-flash-1017.

## What's new in v0.1.1

- **Real DPI metadata in output files.** PNG now gets a `pHYs` chunk (pixels
  per metre) and JPEG gets JFIF density (`units=1`, `Xdensity`/`Ydensity`), so
  viewers and editors see the actual scan resolution instead of a default
  (72/96/144). Written in every colour mode, including `No correction (raw)`;
  preview images are tagged as 75 dpi.
- **200 dpi removed from GUI and CLI.** The scanner's vertical stage runs at
  300 dpi for a 200-dpi request, so the image was stretched vertically by about
  1.5x. If you need 200 dpi, scan at 300 dpi and downscale in an editor. The
  CLI now rejects DPI values outside 75/150/300/600/1200 (2400 remains an
  experimental CLI-only mode).

## Download and run (5 steps)

1. Download `hp5400scan-v0.1.1-win64.zip` below and unpack it **into a folder
   you can write to** (Downloads/Documents), not into `C:\Program Files`.
2. Connect the scanner (USB + power).
3. Bind it to WinUSB with [Zadig](https://zadig.akeo.ie/) x64:
   `Options → List All Devices` → `HP Scanjet 5400C Series` (`03F0` `1105`) →
   `WinUSB (v6.1.7600.16385)` → `Install Driver`.
   The scanner will then disappear from WIA/TWAIN — that is expected.
4. Run `diagnose.bat`; it must print
   `doctor: scanner ready (WinUSB + libusb)`.
5. Start `hp5400gui.exe` (or `scan_document.bat`).

Details: `START-HERE.txt` and `docs/install.md` inside the archive.

> The `.exe` files are not code-signed: on first launch SmartScreen may show
> “Windows protected your PC” → `More info` → `Run anyway`.

## What is inside

- `hp5400scan.exe` — CLI: `--smoke`, `--preview`, `--scan`, `--doctor`,
  `--version` (full list with `--help`);
- `hp5400gui.exe` — WinAPI GUI with profiles, 75 dpi preview and a draggable
  selection frame;
- `hp5400profile.exe` — builds an input ICC profile from colour patches
  (CSV or HLC in the file name: `RAL_250_60_40`, `..._L84_C52_H85`), 60% ROI,
  ΔE00 report, `stats`, `check`, `selftest`;
- colour modes: `Built-in curves`, `No correction (raw)` or your own `.icc`
  (converted to sRGB, tagged in PNG/JPEG);
- `hp5400scan.exe --export-icc` — dump the built-in curves as an ICC profile;
- `diagnose.bat` — driver/USB check without moving the carriage;
- `scan_document.bat`, `scan_photo.bat`, `scan_preview.bat`;
- GIMP 2.10 Python-Fu plug-in (`tools/gimp`; install with
  `tools/install_gimp_plugin.ps1`);
- docs in `docs/`, licenses and `SHA256SUMS.txt`.

## Limitations

- flatbed only; no transparency adapter / film scanning;
- 200 dpi is not supported vertically: use 300 dpi and downscale in an editor;
- USB 1.1: 600 dpi is slow, 2400 dpi is an experimental CLI-only mode;
- 64-bit Windows 10/11 only (UCRT); Windows 7 is not supported;
- metamerism with the CCFL lamp: neutrals and moderate colours are good
  (ΔE00 ≈ 1–3), saturated colours can be 4–10 — a scanner is not a
  spectrophotometer;
- **the GIMP plug-in has not been sufficiently tested** by the author on
  real day-to-day work; treat it as experimental and use the GUI/CLI if it
  misbehaves;
- not a TWAIN/WIA driver: other applications cannot see the scanner.

## Integrity check

```powershell
Get-FileHash .\hp5400scan.exe -Algorithm SHA256
Get-Content .\SHA256SUMS.txt
```

## Credits

- Ivan Rodionov — initiator, requirements/specification, hardware testing;
- AI assistance: deepseek-v4.1-flash-1017 (code, documentation, tests);
- SANE `hp5400` backend authors (Martijn van Oosterhout, Thomas Soumarmon,
  Henning Meier-Geinitz, Bertrik Sikken, Ralph Little);
- libusb-1.0, Little CMS 2, stb_image/stb_image_write.


