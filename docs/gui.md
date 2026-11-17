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
- **Area mm** — `x,y,w,h` в миллиметрах, по умолчанию `0,0,216,297`.
- **Output** — путь к файлу; по умолчанию `build\scans\scan_YYYYMMDD_HHMMSS.png`.
- **Browse...** — выбрать выходной файл.
- **Format** — PNG / JPEG / PPM.
- **Sharpen** — опциональный unsharp mask; рядом задаётся amount 0–200.
- **No color correction** — отключает tone curves и цветовую матрицу.
- **Reset** — сброс настроек.
- **Smoke** — проверить сканер без движения каретки.
- **Preview 75 dpi** — полная страница 75 dpi; результат показывается справа.
- **Preview area** — после preview можно мышью нарисовать прямоугольник;
  координаты автоматически пересчитываются в `Area mm`.
- **Full page / Clear** — сброс области на всю страницу / очистка выделения.
- **Units** — mm / cm / in / px; линейки по верхнему и левому краю preview.
- Окно resizable; preview растягивается на свободное место (в т.ч. maximized).
- Preview рисуется через double buffering; при выделении области перерисовывается только dirty rect.
- **Scan** — скан с выбранными параметрами.
- **Cancel** — named event; CLI завершает скан и выключает лампу.
- **Open in GIMP** — открывает Output в GIMP 2.10.
- **Open folder** — открывает папку с результатом.

Лог CLI сохраняется в `build\hp5400gui.log` и обновляется в окне каждые
500 мс.

## Ограничения v1

- GUI запускает `hp5400scan.exe` как отдельный процесс, а не вызывает scan API напрямую.
- Профили задают только DPI/mode/area; отдельные настройки гаммы пока в CLI.
- Живой прогресс-бар не сделан — есть текстовый лог и статус.
