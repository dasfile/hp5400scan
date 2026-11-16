<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Golden scans

Reference scans made in the Win2000 VM with the original HP driver/software.

- `papyrus_vm_150.dpi.png`
- `papyrus_vm_300.dpi.png`
- `papyrus_vm_600.dpi.png`

These are used to fit and validate the per-channel tone curves in
`src/image_transform.c` and to compare geometry/colour with `hp5400scan.exe`.

The PNG files are intentionally ignored by git (`*.png`); keep them locally.
