<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# hp5400scan v0.1.0

Сканеры **HP ScanJet 5400C / 5470C / 5490C** на Windows 10/11 x64 без
родного kernel-драйвера: WinUSB + libusb, протокол из SANE `hp5400`.

## Скачать и запустить (5 шагов)

1. Скачайте `hp5400scan-v0.1.0-win64.zip` ниже и распакуйте **в папку, куда
   можно писать** (Downloads/Documents), не в `C:\Program Files`.
2. Подключите сканер (USB + питание).
3. Привяжите сканер к WinUSB через [Zadig](https://zadig.akeo.ie/) x64:
   `Options → List All Devices` → `HP Scanjet 5400C Series` (`03F0` `1105`) →
   `WinUSB (v6.1.7600.16385)` → `Install Driver`.
   После этого сканер пропадёт из WIA/TWAIN — это ожидаемо.
4. Запустите `diagnose.bat` — должна появиться строка
   `doctor: scanner ready (WinUSB + libusb)`.
5. Запустите `hp5400gui.exe` (или `scan_document.bat`).

Подробно: `START-HERE.txt` и `docs/install.md` внутри архива.

> Файлы `.exe` не подписаны: при первом запуске SmartScreen может показать
> «Windows protected your PC» → `More info` → `Run anyway`.

## Что внутри

- `hp5400scan.exe` — CLI: `--smoke`, `--preview`, `--scan`, `--doctor`,
  `--version` (полный список — `--help`);
- `hp5400gui.exe` — WinAPI GUI с профилями, preview и областью выделения;
- `hp5400profile.exe` — ICC-профиль по плашкам (CSV или HLC в имени:
  `RAL_250_60_40`, `..._L84_C52_H85`), ROI 60%, ΔE00-отчёт, `stats` и
  `selftest`;
- режимы цвета: `Built-in curves`, `No correction (raw)` или свой `.icc`
  (конвертация в sRGB, тег в PNG/JPEG);
- `hp5400scan.exe --export-icc` — выгрузить встроенные curves в ICC;
- `diagnose.bat` — проверка драйвера/USB без движения каретки;
- `scan_document.bat`, `scan_photo.bat`, `scan_preview.bat`;
- GIMP 2.10 Python-Fu плагин (`tools/gimp`, установка —
  `tools/install_gimp_plugin.ps1`);
- документация в `docs/`, лицензии и `SHA256SUMS.txt`.

## Ограничения

- только планшет (flatbed), TPA/плёнка не поддерживается;
- USB 1.1: 600 dpi медленно, 2400 dpi — экспериментальный CLI-режим;
- 64-bit Windows 10/11 (UCRT), Windows 7 не поддерживается;
- GIMP-плагин требует GIMP 2.10 x64 с Python-Fu.

## Проверка целостности

```powershell
Get-FileHash .\hp5400scan.exe -Algorithm SHA256
Get-Content .\SHA256SUMS.txt
```
