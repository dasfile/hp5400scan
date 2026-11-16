<!-- SPDX-License-Identifier: GPL-2.0-only -->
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

- **DPI** — 75 / 150 / 300 / 600 / 1200.
- **Mode** — color / gray / lineart.
- **Area mm** — `x,y,w,h` в миллиметрах, по умолчанию `0,0,216,297`.
- **Output** — путь к PNG/PPM; кнопка `Browse...`.
- **Preview 75 dpi** — полная страница 75 dpi, сохраняется в Output.
- **Scan** — скан с выбранными параметрами.
- **Cancel** — выставляет named event; CLI завершает скан и выключает лампу.
- **Open in GIMP** — открывает Output в GIMP 2.10.
- **Open folder** — открывает папку с результатом.

Лог CLI сохраняется в `build\hp5400gui.log` и показывается в окне после
завершения скана.

## Ограничения v1

- GUI запускает CLI как отдельный процесс, а не вызывает scan API напрямую.
- Лог появляется после завершения скана.
- Профили A4/фото/custom пока не сделаны — поля задаются вручную.
