<!-- SPDX-License-Identifier: GPL-2.0-only -->
# hp5400scan

User-space утилита для сканера **HP ScanJet 5400C Series** на Windows 10 x64.

Проект общается со сканером напрямую через **WinUSB + libusb-1.0**, используя
протокол, портированный из открытого бэкенда `hp5400` проекта SANE.
Собственный kernel-mode драйвер не требуется.

## Статус

- Phase 0 — каркас и окружение: готово.
- Phase 1 — USB smoke test: готово и проверено на сканере.
- Phase 2 — первый `--preview` 75 dpi: работает; цвет исправлен.
- Phase 3 — CLI (`--scan`, `--dpi`, `--mode`, `--area`, `--output`), PNG и Ctrl+C: готово.
- Phase 4 — качество: цвет исправлен по VM golden, 150/300/600 dpi проверены.
- GUI: `hp5400gui.exe` на WinAPI C — профили A4/Photo/Preview, Smoke, live-лог, Cancel.
- GIMP 2.10: Python-Fu plug-in `Filters → HP5400 → Scan...`.
- Далее — опционально TWAIN DS, error handling и полировка GUI.

Подробный план, текущая точка и инструкции по возврату — в [PLAN.md](PLAN.md).

## Устройство

| Параметр | Значение |
|---|---|
| Модель | HP ScanJet 5470c (в системе — 5400C Series) |
| VID:PID | `03F0:1105` |
| Прошивка | `SilitekIBlizd C3 ScannerV0.84` |
| USB | 1.1 full speed |
| Драйвер | WinUSB (установлен через Zadig) |

## Сборка

Требуется WinLibs GCC x64 (UCRT), CMake, libusb-1.0:

```powershell
# libusb собирается один раз
.\tools\build_libusb.ps1

# сборка проекта
cmake -S . -B build -G "MinGW Makefiles" `
  -DCMAKE_C_COMPILER=C:/mingw64/bin/gcc.exe
cmake --build build -j
```

## Запуск

CLI:

```powershell
.\build\hp5400scan.exe --smoke
.\build\hp5400scan.exe --preview --output preview.png
.\build\hp5400scan.exe --scan --dpi 300 --mode color `
  --area 0,0,216,297 --output scan.png
```

`--smoke` только читает версию прошивки и не двигает каретку.
`--raw` отключает tone curves, `--gamma`/`--invert`/`--swap-rb` — диагностика.

GUI:

```powershell
.\build\hp5400gui.exe
```

GIMP 2.10 Python-Fu:

```powershell
.\tools\install_gimp_plugin.ps1
# перезапустить GIMP → Filters → HP5400 → Scan...
```

Подробнее: [docs/gui.md](docs/gui.md), [docs/gimp.md](docs/gimp.md).

## Лицензия

Проект распространяется под **GNU GPL v2** (`GPL-2.0-only`).
Полный текст — в [COPYING](COPYING).

Файлы, портированные из SANE `hp5400`, сохраняют оригинальные
copyright-заголовки и лицензию GPL-2.0-or-later с SANE linking exception.
Подробности — в [PLAN.md](PLAN.md), раздел 6.
