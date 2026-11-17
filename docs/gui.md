<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# WinAPI GUI (`hp5400gui.exe`)

`hp5400gui.exe` — минимальный GUI на чистом WinAPI C, без C++/Qt/GTK/Python/Tk.
Он запускает `hp5400scan.exe` через `CreateProcess`, показывает лог и умеет
отменять скан через named event `Local\hp5400scan_cancel`.

## Сборка

```powershell
cmake -S . -B build -G "MinGW Makefiles" `
  -DCMAKE_C_COMPILER=C:/mingw64/bin/gcc.exe
cmake --build build -j
```

## Запуск

```powershell
.\build\hp5400gui.exe
```

## Поля

- **Profile** — A4 document / Photo 10x15 / Preview / Custom.
- **DPI** — 75 / 150 / 300 / 600 / 1200.
- **Mode** — color / gray / lineart.
- **Area** — `x,y,w,h` в единицах **Units** (по умолчанию `0,0,216,297` мм).
  Кнопка **Apply** или Enter применяет значения из поля к рамке в preview.
- **Lock size** — перетаскивание рамки мышью двигает её, не меняя размер.
- **Presets** — `Custom`, `20x20 mm`, `50x50 mm`, `100x150 mm`, `A4`.
- **Next patch** — сдвиг рамки на `W + 5 мм` с переносом на новую строку;
  удобно для серий плашек.
- **Output** — путь к файлу; по умолчанию `scans\scan_YYYYMMDD_HHMMSS.png`
  рядом с exe (в dev-сборке — `build\scans\...`).
- **Browse...** — выбрать выходной файл.
- **Format** — PNG / JPEG / PPM.
- **Sharpen** — опциональный unsharp mask; рядом задаётся amount 0–200.
- **No color correction** — отключает встроенные tone curves (identity).
- **Reset** — сброс настроек.
- **Smoke** — проверить сканер без движения каретки.
- **Preview 75 dpi** — полная страница 75 dpi; результат показывается справа.
- **Preview area** — рамка хранится в мм и рисуется поверх preview:
  - без `Lock size` края/углы тянутся «резинкой», внутри — перемещение;
  - с `Lock size` размер фиксирован, рамка только двигается;
  - стрелки — сдвиг на 1 единицу, Shift+стрелки — на 10, Home — в `0,0`,
    Esc — снять выделение;
  - минимальный размер — 1 preview-пиксель (≈0.34 мм), меньше — клампится;
  - если рамка занимает всю страницу (`Full page`), перетаскивание внутри неё
    начинает новое выделение (двигать нечего), курсор при этом `cross`.
- **Full page / Clear** — область на всю страницу / очистка выделения.
- **Units** — mm / cm / in / px; задаёт и единицы поля Area, и линейки.
  `px` = пиксели итогового скана при текущем DPI (`мм = px * 25.4 / dpi`).
  При смене Units числа в поле не переинтерпретируются, поэтому физическая
  область меняется; вычисленный размер всегда виден в статусе
  (`Area: ... mm | ... px @ ... dpi`). GUI передаёт выбранную единицу в CLI
  через `--area-unit`.
- Окно resizable; preview растягивается на свободное место (в т.ч. maximized).
- Preview рисуется через double buffering; при выделении области перерисовывается только dirty rect.
- **Scan** — скан с выбранными параметрами.
- **Cancel** — named event; CLI завершает скан и выключает лампу.
- **Open in GIMP** — открывает Output в GIMP 2.10.
- **Open folder** — открывает папку с результатом.

Лог CLI сохраняется в `hp5400gui.log` рядом с exe (в dev-сборке —
`build\hp5400gui.log`) и обновляется в окне каждые 500 мс.

## Ограничения v1

- GUI запускает `hp5400scan.exe` как отдельный процесс, а не вызывает scan API напрямую.
- Профили задают только DPI/mode/area; отдельные настройки гаммы пока в CLI.
- Живой прогресс-бар не сделан — есть текстовый лог и статус.
