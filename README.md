<!-- SPDX-License-Identifier: GPL-2.0-only -->
# hp5400scan

User-space утилита для сканера **HP ScanJet 5400C Series** на Windows 10 x64.

Проект общается со сканером напрямую через **WinUSB + libusb-1.0**, используя
протокол, портированный из открытого бэкенда `hp5400` проекта SANE.
Собственный kernel-mode драйвер не требуется.

## Статус

- Phase 0 — каркас и окружение: готово.
- Phase 1 — USB smoke test: готово и проверено на сканере.
- Phase 2 — первый `--preview` 75 dpi: работает; PPM 644×878, требуется улучшение контраста.
- Phase 3 — CLI (`--scan`, `--dpi`, `--mode`, `--area`, `--output`), PNG и Ctrl+C: готово.
- Phase 4 — качество: цвет исправлен по VM golden, 150/300/600 dpi проверены.
- Далее — WinAPI GUI (`hp5400gui.exe`) и GIMP Python-Fu plug-in.

Подробный план, текущая точка и инструкции по возврату — в [PLAN.md](PLAN.md).

## Устройство

| Параметр | Значение |
|---|---|
| Модель | HP Scanjet 5400C Series |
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

```powershell
.\build\hp5400scan.exe --smoke
```

`--smoke` только читает версию прошивки и не двигает каретку.

## Лицензия

Проект распространяется под **GNU GPL v2** (`GPL-2.0-only`).
Полный текст — в [COPYING](COPYING).

Файлы, портированные из SANE `hp5400`, сохраняют оригинальные
copyright-заголовки и лицензию GPL-2.0-or-later с SANE linking exception.
Подробности — в [PLAN.md](PLAN.md), раздел 6.
