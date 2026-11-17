<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Third-party notices

## SANE `hp5400` backend

The scanner protocol, calibration and image-reading logic are ported from the
SANE `hp5400` backend.

- Project: <https://gitlab.com/sane-project/backends>
- Snapshot commit: `7bf6abe2bd1b1cb916aa87b6a377a7ee70313eb3`
- Original authors:
  - Martijn van Oosterhout
  - Thomas Soumarmon
  - Henning Meier-Geinitz
  - Bertrik Sikken
  - Ralph Little
- License: **GPL-2.0-or-later with SANE linking exception**

The original copyright headers and the SANE linking exception are preserved in
`src/hp5400/`. Do not remove them.

## libusb

- Project: <https://github.com/libusb/libusb>
- Version: 1.0.30
- License: **LGPL-2.1-or-later**

The release binaries link libusb statically. The libusb source is not committed
to this repository; `tools/build_libusb.ps1` downloads and builds it. The
libusb license text is available in the libusb source distribution.

## Little CMS (lcms2)

- Project: <https://github.com/mm2/Little-CMS>
- Version: 2.16
- License: **MIT** (see `LICENSES/lcms2-MIT.txt`)

The release binaries link lcms2 statically. The lcms2 source is not committed;
`tools/build_lcms2.ps1` downloads and builds it. ICC support is optional: if
lcms2 is missing, CMake builds the scanner without it (`Built-in curves` and
`No correction (raw)` still work).

## stb headers

- Project: <https://github.com/nothings/stb>
- Files: `third_party/stb/stb_image_write.h`, `third_party/stb/stb_image.h`
- License: Public Domain / MIT (see the file headers)

## Build/runtime

The Windows binaries are built with MinGW-w64 GCC (UCRT). They use the UCRT
shipped with Windows 10/11 and do not bundle MinGW runtime DLLs.

Zadig is not bundled. Users install the generic Microsoft WinUSB driver
themselves; see `docs/install.md`.
