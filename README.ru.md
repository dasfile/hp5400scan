<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# hp5400scan

> Русская версия. English version: [README.md](README.md).

User-space утилита для сканера **HP ScanJet 5400C Series** на Windows 10 x64.

Проект общается со сканером напрямую через **WinUSB + libusb-1.0**, используя
протокол, портированный из открытого бэкенда `hp5400` проекта SANE.
Собственный kernel-mode драйвер не требуется.

Это **не универсальный TWAIN-драйвер**: это Windows-порт SANE-бэкенда
`hp5400` плюс собственные CLI, GUI и GIMP-плагин.

## Быстрый старт

1. Скачать Release zip и распаковать **в папку с правом записи**
   (Downloads/Documents), не в `C:\Program Files`.
2. Привязать сканер к **WinUSB** через Zadig — см. [docs/install.md](docs/install.md).
3. Проверить драйвер (каретка не двигается):
   ```powershell
   .\diagnose.bat
   # или: .\hp5400scan.exe --doctor
   ```
4. Запустить GUI:
   ```powershell
   .\hp5400gui.exe
   ```

![GUI](docs/images/gui.png)

Подробная установка: [docs/install.md](docs/install.md).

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

Release zip:

```powershell
.\tools\package_release.ps1 -Version 0.1.0
# dist\hp5400scan-v0.1.0-win64.zip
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
`--doctor` проверяет USB/WinUSB и печатает, что делать (то же делает `diagnose.bat`).
`--dry-run` печатает итоговые параметры (dpi/mode/area в мм) и выходит, не трогая сканер.
`--version` печатает версию.
`--icc profile.icc` — применить input-ICC: curves off → sRGB + sRGB-тег.
`--icc-intent relative|perceptual|saturation|absolute` — intent (по умолчанию relative).
`--no-srgb-tag` — не вшивать sRGB-метаданные в PNG/JPEG.
`--export-icc out.icc` — выгрузить встроенные curves в matrix-shaper ICC.

Цвет: [docs/color.md](docs/color.md) — три режима (Built-in curves / raw / ICC),
профилирование, ограничения.

Профилирование плашек (пошагово — [docs/profiling.md](docs/profiling.md),
справочник по флагам — [docs/hp5400profile.md](docs/hp5400profile.md)).
Всё в одной папке с плашками, вход — `.`, маска или файлы:

```powershell
cd D:\Scans\caparol
..\..\build\hp5400profile.exe stats . --lint
..\..\build\hp5400profile.exe build . --out caparol.icc --report report.md
..\..\build\hp5400profile.exe check . --holdout Lachs_100,Viola_110
..\..\build\hp5400profile.exe selftest
```

`build` можно не писать: `hp5400profile.exe *.png --out profile.icc` —
эквивалентно `build *.png …` (утилита напишет `(assuming "build")`).
`--out` по умолчанию — `profile-ГГГГ-ММ-ДД.icc` рядом с плашками;
`--holdout` заменяет отдельную папку `validate`.

Для RAL Design/Caparol имена файлов несут HLC (`RAL_250_60_40.png`,
`Ginster_140_L84_C52_H85.png`), CSV не нужен; для RAL Classic — CSV.
`--no-color` отключает tone curves и цветовую матрицу (`--raw` — deprecated alias).
`--gamma`/`--invert`/`--swap-rb` — диагностика.
`--sharpen N` — опциональный unsharp mask, по умолчанию выключен.
`--brightness` / `--contrast` — -100..100.
Поддерживаются PNG, JPEG и PPM (`.png`, `.jpg`, `.ppm`).

`--area` задаётся в единицах `--area-unit mm|cm|in|px` (по умолчанию mm):
`px` — пиксели итогового скана при текущем `--dpi` (`мм = px * 25.4 / dpi`).

```powershell
hp5400scan.exe --scan --dpi 1200 `
  --area 66.1,69.7,14.8,7.4 --area-unit mm --output crop.png
```

2400 dpi — экспериментальный режим, только CLI.
При проблемах с цветовыми каналами можно попробовать
`--color-offset 0..24` (по умолчанию 0).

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

Проект распространяется под **GPL-2.0-or-later** (GNU GPL v2 или новее).
Полный текст — в [LICENSE](LICENSE) и [COPYING](COPYING).

Файлы, портированные из SANE `hp5400`, сохраняют оригинальные
copyright-заголовки и лицензию GPL-2.0-or-later с SANE linking exception.
См. [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
