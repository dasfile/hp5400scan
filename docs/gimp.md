<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# GIMP 2.10 Python-Fu plug-in

Плагин вызывает `hp5400scan.exe`, сканирует в PNG и открывает результат в GIMP.

## Установка

```powershell
.\tools\install_gimp_plugin.ps1
```

Скрипт копирует `tools\gimp\hp5400scan.py` в:

```text
%APPDATA%\GIMP\2.10\plug-ins\hp5400scan.py
```

Перезапустить GIMP.

## Использование

Меню:

```text
Filters → HP5400 → Scan...
```

Параметры:

- **DPI** — 300 по умолчанию;
- **Mode** — color / gray / lineart;
- **Area** — `x,y,w,h` в мм, по умолчанию `0,0,216,297`.

После скана PNG загружается через `pdb.gimp_file_load` и открывается в GIMP.

## Путь к hp5400scan.exe

По умолчанию:

```text
D:\work\training\wibe\hpscanjet\build\hp5400scan.exe
```

Можно переопределить переменной окружения:

```powershell
setx HP5400SCAN_EXE "D:\path\to\hp5400scan.exe"
```

GIMP нужно перезапустить после изменения переменной.

## Требования

- GIMP 2.10 x64 с Python-Fu (Python 2.7).
- `hp5400scan.exe` собран и работает (`--smoke`).
