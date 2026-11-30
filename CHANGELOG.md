<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Changelog

## v0.1.1 — 2026-11-30

### Changed

- GUI/CLI: removed 200 dpi. The scanner's vertical stage runs at 300 dpi for
  that request, which stretched the image vertically by 1.5x; scan at 300 dpi
  and downscale in an editor if 200 dpi is needed. CLI now rejects DPI values
  outside 75/150/300/600/1200 (2400 remains experimental).

### Fixed

- PNG and JPEG outputs now carry real resolution metadata: PNG `pHYs` (pixels
  per metre) and JPEG JFIF density. Written in all colour modes, including raw;
  `--no-srgb-tag` suppresses only the sRGB tag. Preview is tagged 75 dpi.

## v0.1.0 — 2026-11-17

First public release.

### Added

- Native Windows 10/11 x64 support through WinUSB + libusb, without a custom
  kernel-mode driver.
- Port of the SANE `hp5400` backend for HP ScanJet 5400C / 5470C / 5490C.
- CLI `hp5400scan.exe`:
  - `--smoke`, `--preview`, `--scan`;
  - `--dpi`, `--mode`, `--area`, `--output`;
  - PPM/PNG, color/gray/lineart;
  - `--raw`, `--invert`, `--gamma`, `--swap-rb` diagnostics;
  - Ctrl+C and named-event cancellation;
  - `--doctor` USB/WinUSB driver check with actionable hints;
  - `--version`.
- `diagnose.bat` and `START-HERE.txt` for first-run setup.
- Release zip is built from `packaging/release-files.txt`, so the local script
  and CI ship the same files; developer docs are excluded.
- Native WinAPI GUI `hp5400gui.exe`:
  - profiles A4/Photo/Preview/Custom;
  - Smoke, Preview, Scan, Cancel;
  - live log, timestamped output, Open in GIMP, Open folder.
- GUI: `Area` and `Output` have a splitter grip: drag to resize, double-click
  to fit the content; defaults are 180/420 px and are saved in `hp5400gui.ini`
  (`[layout]`), `Reset` restores them. `X`/`Y`/`Apply`/`Lock size`/preset/
  `Next patch` follow the `Area` field as one compact group, and
  `Browse...`/`Format` follow `Output`; extra space stays on the right.
  Default window is 1280×820, minimum width 1160. `Ctrl+A` works in `Output`
  and Enter there starts a scan. `Save` in the file dialog now selects the name
  **and starts a scan**; only `Scan` asks about overwriting an existing file and
  that prompt defaults to **Yes** (Enter or Space confirms,
  `No` cancels) and shows the hint `Enter or Space = Yes`. Note: Esc does not
  dismiss a `Yes/No` message box (Windows only closes dialogs that have a
  Cancel button);
  `Browse...` no longer prompts.
- GUI: `Preview 75 dpi` writes to a temporary file
  (`%TEMP%\hp5400scan-preview.ppm`) and never overwrites the `Output`
  file; scanning over an existing file asks for confirmation (default `No`)
  and logs `[OVERWRITE] declined` on refusal. The resolved output path is
  logged as `[SCAN] output: ...`.
- GIMP 2.10 Python-Fu plug-in (`Filters → HP5400 → Scan...`).
- GIMP plug-in: optional input ICC profile — dialog field
  `ICC profile (optional)` or `HP5400SCAN_ICC`; `install_gimp_plugin.ps1 -IccPath`
  sets the user variable. Empty field keeps built-in curves.
- GUI: startup `--doctor` check; on failure it shows a dialog and can open
  `docs\install.md`.
- GUI: parametric selection frame — `Apply`/Enter for exact `x,y,w,h`,
  `Lock size`, drag/resize, arrow-key nudge, size presets, `Next patch`.
- GUI: `X`/`Y` position fields (unit-aware, Enter moves the frame), `Ctrl+A`
  in `Area`/`X`/`Y`, and an explicit `Custom` preset that focuses `Area`;
  manual edits switch the preset back to `Custom`. `Next patch` logs the new
  position.
- GUI: `Units` now defines the unit of the `Area` field and is passed to the
  CLI as `--area-unit` (previously the combo affected only the rulers and the
  numbers were always sent as millimetres).
- CLI: `--area-unit px` (output pixels at `--dpi`) and `--dry-run` for safe
  parameter checks without moving the scanner.
- Per-channel tone curves matched against Win2000 VM golden scans
  (150/300/600 mean RGB now matches the VM).
- Optional `--sharpen` unsharp mask with configurable amount, off by default.
- `--no-color` replaces the misleading `--raw` (`--raw` kept as alias).
- JPEG output (`.jpg`/`.jpeg`) and `--brightness` / `--contrast`.
- Colour management: optional static lcms2 2.16 with three explicit modes
  (`Built-in curves`, `No correction (raw)`, input `ICC`), plus `--icc`,
  `--icc-intent`, `--no-srgb-tag` and `--export-icc`. Output PNG/JPEG files are
  tagged as sRGB by default.
- GUI: `Color` combo replaces the `No color correction` checkbox; profiles are
  discovered next to the exe and the choice is stored in `hp5400gui.ini`.
- GUI: optional tone-only `Gamma` field (`0` = built-in curves, `>0` passes
  `--gamma N`); disabled for raw/ICC because ICC already contains its TRC.
- `hp5400profile.exe`: builds an ICC input profile from scanned patches
  (CSV `code;L;a;b` or `code;R;G;B`, or RGB in filenames), ROI 60% per axis with
  sigma-clipping, ΔE00 report, `check` against held-out patches, `template`
  and a scanner-free `selftest`.
- `hp5400profile`: HLC codes from filenames — RAL Design (`RAL_250_60_40`) and
  Caparol (`..._L84_C52_H85`) are converted to Lab without a CSV; new `stats`
  command prints RGB/σ/MAD/clipping and the source files per patch, and warns
  when one HLC code comes from non-repeat filenames.
- `hp5400profile stats` reports a top-bottom illumination gradient per patch
  (`grad` column; warns on a strong gradient or one that differs from the rest
  of the set) and gained `--lint`: ΔE outliers, inverted `L` order inside a hue
  family and near-duplicate HLC declarations — it catches typos like `L55`
  against `L75`.
- `hp5400profile` accepts positional inputs (`.`, `*.png`, or a file list) for
  `stats`/`build`/`check`; wildcards are expanded by the tool, so the same
  command works in cmd.exe and PowerShell. `--out` defaults to
  `profile-YYYY-MM-DD.icc` next to the patches, `--report` is optional, and
  `check` picks the only `.icc` in the folder automatically.
- `--holdout CODE[,CODE...]` keeps patches out of the fit (build) and checks
  only them (check), so no `validate\` folder with duplicated scans is needed.
- The first argument is treated as an input when it is `.`, a mask or an
  existing path, so `hp5400profile *.png --out profile.icc` builds without the
  explicit `build` word (it prints `(assuming "build")`).
- README is now bilingual: `README.md` (English, primary) and `README.ru.md`.
- `docs/hp5400profile.md` — CLI reference for the profiler (inputs,
  positional paths and masks, defaults, `--holdout`, `--lint`, return codes);
  the tool's `--help` output and the README quick start were updated to match.
- Credits: project initiated and specified by Ivan Rodionov; development
  assistance by AI model deepseek-v4.1-flash-1017. The GIMP plug-in is marked
  as experimental (not sufficiently tested by the author). Release notes are
  now in English.
- `profiles/` ships `caparol1.icc` as an example input profile with a README
  that documents its hardware/lamp dependency and the measured ΔE.
- `hp5400profile` gained `--despeckle N` (N = 1…3): isolated dust inside the ROI
  is replaced by the local median before measuring; files on disk are untouched.
  Measured effect of dust itself is ≤0.2 codes, so retouching patches by hand is
  no longer needed.
- Build scripts: `tools/build_libusb.ps1` and `tools/build_lcms2.ps1` now run
  `configure` and `make` in separate bash invocations (MSYS2 autoconf can
  re-exec the shell and drop the rest of a combined script), ignore harmless
  stderr output (curl progress, compiler warnings) and rely on exit codes.
  Verified from a fresh clone (build → `dist` archive, 34 files).
- Shared `scan_api` layer for CLI and future GUI direct use.
- GUI: No color correction, sharpen amount, format selector, Reset.
- GUI preview: page aspect, vertical orientation fix, area selection.
- GUI preview: RGB→BGR conversion for 24-bit DIB, so colours are correct.
- GUI: resizable layout, rulers in mm/cm/in/px, Units selector.
- Preview geometry: fixed X-axis compression (absolute right/bottom in preview_dest).
- Preview flicker: double buffering, no background erase, dirty-rect selection redraw.
- CLI: `--area-unit mm|cm|in`; `--color-offset` diagnostic for experimental 2400 dpi.
- 2400 dpi documented as experimental; GUI remains capped at 1200.
- Documentation, GPLv2 licensing and third-party notices.

### Fixed

- Removed erroneous 8-bit inversion; the scanner returns positive RGB.
- Corrected `iColourOffset` to 0 for normal scans.
- Added lamp warm-up before calibration.
- Fixed `SetDefaultGamma` loop bound (65336 → 65536).
- GIMP plug-in: removed the hard-coded developer path; the exe is now found via
  `HP5400SCAN_EXE`, next to the plug-in, or in `PATH`, and the installer sets
  `HP5400SCAN_EXE` automatically.
- Raw (`No correction`) scans are no longer tagged as sRGB: device RGB is not
  sRGB. The tag is added only for `Built-in curves` and ICC output.
- GUI: drag-to-select works again after a preview — the default full-page area
  no longer swallows the mouse (a full-page rectangle has nowhere to move, so a
  drag inside it starts a new selection); the `Area` field now updates after a
  mouse selection and shows the active unit.

### Limitations

- Flatbed only; TPA/film scanning is not supported.
- GIMP 2.10 x64 with Python-Fu is required for the GIMP plug-in.
- The GIMP plug-in is a Python `.py` plugin, not a TWAIN/DLL driver.
- Binaries are unsigned; Windows SmartScreen may warn.
- Scanner is USB 1.1; 600+ dpi scans are slow.
- 1200 dpi is not yet validated; 2400 dpi is not enabled by default.
